#include "SoundSpaceEngine.h"
#include "Persistence.h"
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>

namespace core {

namespace {

const char* kCoverPalette[] = {
    "#1db954", "#5038a0", "#e8115b", "#1e3264", "#dc148c",
    "#006450", "#8d67ab", "#b02897", "#d84000", "#477d95",
    "#0d73ec", "#ba5d07", "#27856a", "#af2896", "#e13300"
};
const int kPaletteCount = 15;

std::string pickColorForId(int id) {
    int idx = (id >= 0 ? id : -id) % kPaletteCount;
    return kCoverPalette[idx];
}

bool containsSubstringLower(const std::string& haystack, const std::string& needleLower) {
    if (needleLower.empty()) return true;
    std::string h = dsa::toLowerCopy(haystack);
    return h.find(needleLower) != std::string::npos;
}

} // namespace

SoundSpaceEngine::SoundSpaceEngine(const std::string& dataDir)
    : historyStack_(100),
      undoStack_(100),
      shufflePos_(-1),
      nextSongId_(1),
      nextPlaylistId_(1),
      currentSongId_(-1),
      activePlaylistId_(-1),
      isPlaying_(false),
      shuffleEnabled_(false),
      repeatMode_(RepeatMode::OFF),
      lastPlaybackSource_("library"),
      dataDir_(dataDir) {
    std::srand(static_cast<unsigned int>(std::time(nullptr)));
}

int SoundSpaceEngine::findSongIndexById(int songId) const {
    for (int i = 0; i < library_.size(); ++i) {
        if (library_[i].id == songId) return i;
    }
    return -1;
}

int SoundSpaceEngine::findPlaylistIndexById(int playlistId) const {
    for (int i = 0; i < playlists_.size(); ++i) {
        if (playlists_[i].id() == playlistId) return i;
    }
    return -1;
}

void SoundSpaceEngine::rebuildTitleIndex() {
    titleIndex_.clear();
    for (int i = 0; i < library_.size(); ++i) {
        titleIndex_.insert(library_[i].title, library_[i].id);
    }
}

void SoundSpaceEngine::rebuildRepeatRing() {
    repeatAllRing_.clear();
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1) {
            dsa::DynamicArray<int> ids = playlists_[pIdx].getTrackIds();
            for (int i = 0; i < ids.size(); ++i) {
                if (findSongIndexById(ids[i]) != -1) {
                    repeatAllRing_.append(ids[i]);
                }
            }
        }
    } else {
        for (int i = 0; i < library_.size(); ++i) {
            repeatAllRing_.append(library_[i].id);
        }
    }
    if (currentSongId_ > 0) {
        repeatAllRing_.setCursorByValue(currentSongId_);
    } else {
        repeatAllRing_.resetCursor();
    }
}

void SoundSpaceEngine::rebuildShuffleOrder(int anchorSongId) {
    shuffleOrder_.clear();
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1) {
            dsa::DynamicArray<int> ids = playlists_[pIdx].getTrackIds();
            for (int i = 0; i < ids.size(); ++i) {
                if (findSongIndexById(ids[i]) != -1) {
                    shuffleOrder_.pushBack(ids[i]);
                }
            }
        }
    } else {
        for (int i = 0; i < library_.size(); ++i) {
            shuffleOrder_.pushBack(library_[i].id);
        }
    }

    // Manual Fisher-Yates shuffle
    for (int i = shuffleOrder_.size() - 1; i > 0; --i) {
        int j = std::rand() % (i + 1);
        shuffleOrder_.swapElements(i, j);
    }

    // Place anchor song at position 0 if present so shuffle starts cleanly from current song
    shufflePos_ = -1;
    if (anchorSongId > 0) {
        for (int i = 0; i < shuffleOrder_.size(); ++i) {
            if (shuffleOrder_[i] == anchorSongId) {
                shuffleOrder_.swapElements(0, i);
                shufflePos_ = 0;
                break;
            }
        }
    }
}

int SoundSpaceEngine::resolveNextLinearSongId() const {
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1 && !playlists_[pIdx].empty()) {
            const Playlist& pl = playlists_[pIdx];
            int idx = pl.indexOf(currentSongId_);
            if (idx == -1) return pl.getSongAt(0);
            if (idx + 1 < pl.size()) return pl.getSongAt(idx + 1);
            return -1;
        }
    }
    if (library_.empty()) return -1;
    int idx = findSongIndexById(currentSongId_);
    if (idx == -1) return library_[0].id;
    if (idx + 1 < library_.size()) return library_[idx + 1].id;
    return -1;
}

void SoundSpaceEngine::recordCurrentInHistory() {
    if (currentSongId_ > 0 && findSongIndexById(currentSongId_) != -1) {
        historyStack_.push(currentSongId_);
    }
}

bool SoundSpaceEngine::loadFromDisk() {
    if (Persistence::hasSavedData(dataDir_)) {
        if (Persistence::loadAll(*this, dataDir_)) {
            return true;
        }
    }
    seedDefaultLibrary();
    saveToDisk();
    return true;
}

bool SoundSpaceEngine::saveToDisk() const {
    return Persistence::saveAll(*this, dataDir_);
}

void SoundSpaceEngine::seedDefaultLibrary() {
    resetAll();
    Persistence::ensureDataDirectories(dataDir_);

    // Prefer compressed local .mp3 tracks when present; fall back to generating .wav demo tracks
    std::string audioDir = dataDir_ + "/audio/";
    auto resolveDemoAudio = [&](const std::string& stem, double freq) -> std::string {
        std::string mp3Name = stem + ".mp3";
        std::ifstream mp3Check((audioDir + mp3Name).c_str(), std::ios::binary);
        if (mp3Check.is_open()) {
            return mp3Name;
        }
        std::string wavName = stem + ".wav";
        Persistence::generateSampleWav(audioDir + wavName, freq, 14);
        return wavName;
    };

    std::string a1 = resolveDemoAudio("midnight_pulse", 261.63);
    std::string a2 = resolveDemoAudio("velvet_horizon", 293.66);
    std::string a3 = resolveDemoAudio("deep_focus_ambient", 220.00);

    Song s1  = addSong("Midnight Pulse (Real Audio)", "Lumen & Static", "After Hours Telemetry", "Electronic", 14, a1, "#5038a0", "", "/covers/song_1.webp");
    Song s2  = addSong("Velvet Horizon (Real Audio)", "Sora Vance", "Nocturne Echoes", "Lo-Fi", 14, a2, "#1e3264", "", "/covers/song_2.webp");
    Song s3  = addSong("Deep Focus Ambient (Real Audio)", "Kairo Synthesis", "Code & Flow", "Classical", 14, a3, "#006450", "", "/covers/song_3.webp");
    Song s4  = addSong("Starboy (feat. Daft Punk)", "The Weeknd", "Starboy", "Pop", 230, "", "#e8115b", "yt:3_g2un5M350", "/covers/song_4.webp");
    Song s5  = addSong("Midnight City", "M83", "Hurry up, We're Dreaming", "Electronic", 244, "", "#8d67ab", "yt:K8v_DaCcORQ", "/covers/song_5.webp");
    Song s6  = addSong("Nightcall", "Kavinsky", "Nightcall", "Electronic", 258, "", "#dc148c", "yt:LfgNorryffc", "/covers/song_6.webp");
    Song s7  = addSong("Snowfall", "Oneheart & reidenshi", "Snowfall - Single", "Lo-Fi", 124, "", "#477d95", "yt:OtLcqr3RQJY", "/covers/song_7.webp");
    Song s8  = addSong("Do I Wanna Know?", "Arctic Monkeys", "AM", "Rock", 272, "", "#d84000", "yt:pqrUQrAcfo4", "/covers/song_8.webp");
    Song s9  = addSong("HUMBLE.", "Kendrick Lamar", "DAMN.", "Hip-Hop", 177, "", "#ba5d07", "yt:H4RELGc9su8", "/covers/song_9.webp");
    Song s10 = addSong("Take Five", "Dave Brubeck", "Dave Brubeck's Greatest Hits", "Jazz", 324, "", "#0d73ec", "yt:ryA6eHZNnXY", "/covers/song_10.webp");
    Song s11 = addSong("Apocalypse", "Cigarettes After Sex", "Cigarettes After Sex", "Indie", 290, "", "#27856a", "yt:DdI598gKkKw", "/covers/song_11.webp");
    Song s12 = addSong("Experience", "Ludovico Einaudi", "In a Time Lapse", "Classical", 315, "", "#6b4c9a", "yt:2MHsDNV9lgY", "/covers/song_12.webp");
    Song s13 = addSong("Instant Crush", "Daft Punk & Julian Casablancas", "Random Access Memories", "Electronic", 338, "", "#1db954", "yt:khnokW3Mw24", "/covers/song_13.webp");
    Song s14 = addSong("Sweater Weather", "The Neighbourhood", "I Love You.", "Indie", 240, "", "#b02897", "yt:cULQhvuq1Zc", "/covers/song_14.webp");
    Song s15 = addSong("SICKO MODE", "Travis Scott", "ASTROWORLD", "Hip-Hop", 313, "", "#e13300", "yt:NQbkGDoD7B0", "/covers/song_15.webp");
    Song s16 = addSong("Bohemian Rhapsody", "Queen", "A Night At The Opera", "Rock", 354, "", "#9e1c34", "yt:BSTsnWoslP4", "/covers/song_16.webp");
    Song s17 = addSong("Cornfield Chase", "Hans Zimmer", "Interstellar (Original Motion Picture Soundtrack)", "Classical", 127, "", "#2d46b9", "yt:7GlsxNI4LVI", "/covers/song_17.webp");
    Song s18 = addSong("So What", "Miles Davis", "Kind of Blue", "Jazz", 548, "", "#148a08", "yt:9rD3zdscDRQ", "/covers/song_18.webp");
    Song s19 = addSong("Cigarettes out the Window", "TV Girl", "Who Really Cares", "Indie Pop", 199, "", "#e8115b", "yt:7j6C9METNm0", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/f7/48/1b/f7481be7-f879-64de-fccb-9a464aa7506f/190394310509_cover.jpg/300x300bb.jpg");
    Song s20 = addSong("Lovers Rock", "TV Girl", "French Exit", "Indie Pop", 214, "", "#dc148c", "yt:j_sG_Juncn8", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg");
    Song s21 = addSong("Blue Hair", "TV Girl", "Death of a Party Girl", "Indie Pop", 217, "", "#5038a0", "yt:abW7Cr9Vo_M", "https://is1-ssl.mzstatic.com/image/thumb/Music112/v4/20/da/1f/20da1f3c-be52-7117-034b-ee156b301350/192914313670_cover.jpg/300x300bb.jpg");
    Song s22 = addSong("Loving Machine", "TV Girl", "Who Really Cares", "Indie Pop", 227, "", "#b02897", "yt:5tpQaCAq6Qc", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/f7/48/1b/f7481be7-f879-64de-fccb-9a464aa7506f/190394310509_cover.jpg/300x300bb.jpg");
    Song s23 = addSong("Louise", "TV Girl", "French Exit", "Indie Pop", 194, "", "#e8115b", "yt:qMwRRV_mFQE", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg");
    Song s24 = addSong("Taking What's Not Yours", "TV Girl", "Who Really Cares", "Indie Pop", 206, "", "#5038a0", "yt:Z_bRcz9ujIw", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/f7/48/1b/f7481be7-f879-64de-fccb-9a464aa7506f/190394310509_cover.jpg/300x300bb.jpg");
    Song s25 = addSong("It Almost Worked", "TV Girl", "The Night in Question: French Exit Outtakes", "Indie Pop", 152, "", "#dc148c", "yt:PBnperdXD60", "https://is1-ssl.mzstatic.com/image/thumb/Music112/v4/a8/f5/83/a8f58339-b12e-92fa-3806-4ab338a18b5f/195079449864_cover.jpg/300x300bb.jpg");
    Song s26 = addSong("The Blonde", "TV Girl", "French Exit", "Indie Pop", 228, "", "#b02897", "yt:oRqJ0EFXmgo", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg");
    Song s27 = addSong("Hate Yourself", "TV Girl", "French Exit", "Indie Pop", 214, "", "#e8115b", "yt:9d_4Dltgrsg", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg");
    Song s28 = addSong("Birds Dont Sing", "TV Girl", "French Exit", "Indie Pop", 209, "", "#dc148c", "yt:KTyrYafcS3Y", "https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg");
    Song s29 = addSong("Tere Pyar Main", "Kaavish", "Gunkali (Original Score)", "Soundtrack", 303, "", "#1db954", "yt:d1neWwouL78", "/covers/song_20.webp");
    Song s30 = addSong("O Yaara", "Abdul Hannan & Kaavish", "O Yaara - Single", "Pop", 276, "", "#e8115b", "yt:8AvgNeCOFQs", "/covers/song_21.webp");
    Song s31 = addSong("Faasle", "Kaavish & Qurat-ul-Ain Balouch", "Coke Studio Season 10: Episode 2 - EP", "Worldwide", 311, "", "#5038a0", "yt:ZXtsN7G28Xw", "/covers/song_22.webp");
    Song s32 = addSong("Intezaar", "Kaavish", "Intezaar - Single", "Worldwide", 266, "", "#0d73ec", "yt:DLMgHa3OamU", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/a9/75/5f/a9755f09-12fd-380f-b6cb-bed8ec97d6fd/823000331093.png/300x300bb.jpg");
    Song s33 = addSong("Tairay Naam", "Kaavish", "Tairay Naam - Single", "Worldwide", 328, "", "#8d67ab", "yt:ly5yxKPSPZo", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/0c/4a/42/0c4a4213-c5e9-1640-e0ef-f741569826bb/198595977637.jpg/300x300bb.jpg");
    Song s34 = addSong("Nindiya Re (Studio Version)", "Kaavish", "Nindiya Re (Studio Version) - Single", "Worldwide", 226, "", "#1db954", "yt:ZC-FEaxUAeQ", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/15/de/f8/15def848-1a91-b8e1-91d1-9138f418d913/195267772750.jpg/300x300bb.jpg");
    Song s35 = addSong("Daikho", "Kaavish", "Gunkali (Original Score)", "Soundtrack", 243, "", "#1db954", "yt:rmc13C10G5o", "https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/2c/b1/ed/2cb1ed46-6c05-6b4c-b372-8a57fb957bd4/859748851470_cover.jpg/300x300bb.jpg");
    Song s36 = addSong("Pehli Nazar Mein", "Atif Aslam & Pritam", "Race (Original Motion Picture Soundtrack)", "Bollywood", 313, "", "#ff7a18", "yt:swcCuuQKGJ4", "https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/38/44/21/384421ca-69a0-83f2-0a34-88653d45db97/8901854001385.jpg/300x300bb.jpg");
    Song s37 = addSong("Tere Liye", "Atif Aslam & Shreya Ghoshal", "Prince (Original Motion Picture Soundtrack)", "Bollywood", 280, "", "#e8115b", "yt:5U5Ru0nTiUM", "https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/88/92/1d/88921d57-d5b1-25f7-8897-3dbb3858e1d4/8901854003938.jpg/300x300bb.jpg");
    Song s38 = addSong("Tu Jaane Na", "Atif Aslam & Pritam", "Ajab Prem Ki Ghazab Kahani (Original Motion Picture Soundtrack)", "Bollywood", 342, "", "#5038a0", "yt:FA_J8XwpCaQ", "https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/43/fb/d8/43fbd870-9a3b-ccd9-8866-2a2c6dc48287/8901854003792.jpg/300x300bb.jpg");
    Song s39 = addSong("Woh Lamhe Woh Baatein", "Roop Kumar Rathod, Sayeed Quadri, Mithoon, Naresh Sharma & Atif Aslam", "Zeher (Original Motion Picture Soundtrack)", "Bollywood", 320, "", "#ba5d07", "yt:-xjhuuVXcF0", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/9d/4e/5a/9d4e5a11-1eb8-ae96-eb4b-cf01c89f583c/0602465590869.jpg/300x300bb.jpg");
    Song s40 = addSong("Aadat", "Jal, Mithoon & Atif Aslam", "Kalyug (Original Motion Picture Soundtrack)", "Bollywood", 334, "", "#1e3264", "yt:tjsckg5t1k8", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/27/41/48/27414810-2929-aa34-e145-000948a5c8b7/0602465586596.jpg/300x300bb.jpg");
    Song s41 = addSong("Dil Diyan Gallan", "Vishal & Shekhar & Atif Aslam", "Tiger Zinda Hai (Original Motion Picture Soundtrack)", "Bollywood", 261, "", "#d84000", "yt:u5DCgnh8S9M", "https://is1-ssl.mzstatic.com/image/thumb/Music115/v4/55/16/15/5516155a-733c-800c-1081-e5e982e8a603/849486091696_cover.jpg/300x300bb.jpg");
    Song s42 = addSong("Bhool", "Murtaza Qizilbash", "Bhool - Single", "Alternative", 245, "", "#1db954", "yt:J03k42UlJVE", "/covers/song_24.webp");
    Song s43 = addSong("Hum", "Murtaza Qizilbash", "Hum - Single", "Pop", 275, "", "#1db954", "yt:6Zt4P1scOwE", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/e1/a8/20/e1a8205c-3dbb-4560-a456-ada694240043/artwork.jpg/300x300bb.jpg");
    Song s44 = addSong("Tum", "Murtaza Qizilbash", "Tum - Single", "Pop", 259, "", "#5038a0", "yt:tdnkkMK3N88", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/0a/b3/c2/0ab3c2df-dd14-7bd4-06d6-9de680adbb86/artwork.jpg/300x300bb.jpg");
    Song s45 = addSong("Har Baar", "Murtaza Qizilbash & Samar Jafri", "Har Baar - Single", "Indie Pop", 250, "", "#0d73ec", "yt:5bB08G0zHHY", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/55/9e/e3/559ee351-a52b-0c9e-dbdc-4dcf6cc167b0/8718521249762.jpg/300x300bb.jpg");
    Song s46 = addSong("Sila", "Abdul Hannan & Murtaza Qizilbash", "Khasara - Single", "Indie Pop", 248, "", "#27856a", "yt:VBCDraPBsp4", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/5e/61/8d/5e618d5b-3d45-a42b-d968-e2f033df97e9/5026854838427.jpg/300x300bb.jpg");
    Song s47 = addSong("Pyaar Mein", "Murtaza Qizilbash", "Pyaar Mein - Single", "Singer/Songwriter", 216, "", "#148a08", "yt:csM5XqwOsjw", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/38/43/2d/38432d2c-8808-764e-579e-907ae6a86924/artwork.jpg/300x300bb.jpg");
    Song s48 = addSong("Tera Hone Laga Hoon", "Atif Aslam, Alisha Chinai & Pritam", "Ajab Prem Ki Ghazab Kahani (Original Motion Picture Soundtrack)", "Bollywood", 300, "", "#ff7a18", "yt:oeYgD5w3NQo", "https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/43/fb/d8/43fbd870-9a3b-ccd9-8866-2a2c6dc48287/8901854003792.jpg/300x300bb.jpg");
    Song s49 = addSong("Tajdar-E-Haram (Coke Studio Season 8)", "Atif Aslam", "Tajdar-E-Haram (Coke Studio Season 8) - EP", "Worldwide", 617, "", "#ba5d07", "yt:vNFqBLI6IIA", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/41/67/ad/4167ad0c-1dfd-6655-d62d-61d3059cdd10/7316476372880.jpg/300x300bb.jpg");
    Song s50 = addSong("Tere Sang Yaara", "Atif Aslam", "Rustom (Original Motion Picture Soundtrack)", "Bollywood", 286, "", "#e8115b", "yt:9a26mBBK4jE", "https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/69/b6/ae/69b6ae82-7a4f-211e-2798-7079d57c86a7/840780181106.png/300x300bb.jpg");
    Song s51 = addSong("Main Rang Sharbaton Ka", "Atif Aslam, Chinmayi Sripada & Pritam", "Phata Poster Nikhla Hero (Original Motion Picture Soundtrack)", "Bollywood", 263, "", "#d84000", "yt:cE4atI_v-Z0", "https://is1-ssl.mzstatic.com/image/thumb/Music114/v4/02/98/a6/0298a63c-c22f-52d9-a62c-1e7c19980a3a/8901854030330.jpg/300x300bb.jpg");
    Song s52 = addSong("Loneliness", "Decalius", "Dehumanizing Loneliness", "Rock", 323, "", "#1e3264", "yt:jbNZym6bEt8", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg");
    Song s53 = addSong("A Miserable Life...", "Decalius", "Dehumanizing Loneliness", "Rock", 256, "", "#1e3264", "yt:DEuhdR9Cf_E", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg");
    Song s54 = addSong("Misanthropy", "Decalius", "Dehumanizing Loneliness", "Rock", 357, "", "#1e3264", "yt:vImTmsdpDTk", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg");
    Song s55 = addSong("Frustrated (Version 2)", "Decalius", "Dehumanizing Loneliness", "Rock", 277, "", "#1e3264", "yt:IyQojEnhZ5c", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg");
    Song s56 = addSong("Shotgun", "Decalius", "Dehumanizing Loneliness", "Rock", 272, "", "#1e3264", "yt:b79RfAahddw", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg");
    Song s57 = addSong("Laughing", "Decalius", "Dehumanizing Loneliness", "Rock", 230, "", "#1e3264", "yt:ygGc4qVSnk0", "https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg");

    // Mark a few liked tracks
    toggleLikeSong(s1.id);
    toggleLikeSong(s2.id);
    toggleLikeSong(s4.id);
    toggleLikeSong(s7.id);
    toggleLikeSong(s10.id);

    // Create starter playlists backed by DoublyLinkedList
    Playlist p2 = createPlaylist("Peak TV Girl", "Hypnotic indie pop, sample-heavy heartbreak, and French Exit classics.", "#e8115b");
    addSongToPlaylist(p2.id(), s19.id, -1, false);
    addSongToPlaylist(p2.id(), s20.id, -1, false);
    addSongToPlaylist(p2.id(), s21.id, -1, false);
    addSongToPlaylist(p2.id(), s22.id, -1, false);
    addSongToPlaylist(p2.id(), s23.id, -1, false);
    addSongToPlaylist(p2.id(), s24.id, -1, false);
    addSongToPlaylist(p2.id(), s25.id, -1, false);
    addSongToPlaylist(p2.id(), s26.id, -1, false);
    addSongToPlaylist(p2.id(), s27.id, -1, false);
    addSongToPlaylist(p2.id(), s28.id, -1, false);

    Playlist p5 = createPlaylist("Melancholic Kaavish", "Soulful acoustic ballads and timeless Pakistani indie melodies.", "#0d73ec");
    addSongToPlaylist(p5.id(), s29.id, -1, false);
    addSongToPlaylist(p5.id(), s30.id, -1, false);
    addSongToPlaylist(p5.id(), s31.id, -1, false);
    addSongToPlaylist(p5.id(), s32.id, -1, false);
    addSongToPlaylist(p5.id(), s33.id, -1, false);
    addSongToPlaylist(p5.id(), s34.id, -1, false);
    addSongToPlaylist(p5.id(), s35.id, -1, false);

    Playlist p6 = createPlaylist("Atif Aslam Classics", "Iconic Bollywood ballads and unforgettable vocal anthems.", "#ff7a18");
    addSongToPlaylist(p6.id(), s36.id, -1, false);
    addSongToPlaylist(p6.id(), s37.id, -1, false);
    addSongToPlaylist(p6.id(), s38.id, -1, false);
    addSongToPlaylist(p6.id(), s39.id, -1, false);
    addSongToPlaylist(p6.id(), s40.id, -1, false);
    addSongToPlaylist(p6.id(), s41.id, -1, false);
    addSongToPlaylist(p6.id(), s48.id, -1, false);
    addSongToPlaylist(p6.id(), s49.id, -1, false);
    addSongToPlaylist(p6.id(), s50.id, -1, false);
    addSongToPlaylist(p6.id(), s51.id, -1, false);

    Playlist p7 = createPlaylist("Goat Qazilbash", "Murtaza Qizilbash essentials - raw emotion, acoustic warmth, and late-night indie.", "#1db954");
    addSongToPlaylist(p7.id(), s42.id, -1, false);
    addSongToPlaylist(p7.id(), s43.id, -1, false);
    addSongToPlaylist(p7.id(), s44.id, -1, false);
    addSongToPlaylist(p7.id(), s45.id, -1, false);
    addSongToPlaylist(p7.id(), s46.id, -1, false);
    addSongToPlaylist(p7.id(), s47.id, -1, false);

    Playlist p8 = createPlaylist("Don't Listen at 3AM", "Decalius - Dehumanizing Loneliness. Bleak, atmospheric late-night DSBM.", "#1e3264");
    addSongToPlaylist(p8.id(), s52.id, -1, false);
    addSongToPlaylist(p8.id(), s53.id, -1, false);
    addSongToPlaylist(p8.id(), s54.id, -1, false);
    addSongToPlaylist(p8.id(), s55.id, -1, false);
    addSongToPlaylist(p8.id(), s56.id, -1, false);
    addSongToPlaylist(p8.id(), s57.id, -1, false);

    // Seed initial queue and priority queue for immediate visual richness
    enqueuePriority(s2.id, 5, false);
    enqueueRegular(s4.id, false);
    enqueueRegular(s7.id, false);

    // Set initial ready track (paused)
    currentSongId_ = s1.id;
    activePlaylistId_ = -1;
    isPlaying_ = false;
    repeatMode_ = RepeatMode::ALL;
    rebuildRepeatRing();
}

Song SoundSpaceEngine::addSong(const std::string& title,
                               const std::string& artist,
                               const std::string& album,
                               const std::string& genre,
                               int durationSec,
                               const std::string& audioFile,
                               const std::string& coverColor,
                               const std::string& streamUrl,
                               const std::string& artworkUrl) {
    int id = nextSongId_++;
    int safeDur = (durationSec > 0) ? durationSec : 180;
    std::string color = coverColor.empty() ? pickColorForId(id) : coverColor;

    Song song(id, title, artist, album, genre, safeDur, audioFile, color, false, 0, streamUrl, artworkUrl);
    library_.pushBack(song);
    titleIndex_.insert(song.title, song.id);
    if (activePlaylistId_ == -1) {
        rebuildRepeatRing();
    }
    return song;
}

bool SoundSpaceEngine::updateSong(int songId,
                                  const std::string& title,
                                  const std::string& artist,
                                  const std::string& album,
                                  const std::string& genre,
                                  int durationSec,
                                  const std::string& audioFile) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;

    std::string oldTitle = library_[idx].title;
    library_[idx].title = title;
    library_[idx].artist = artist;
    library_[idx].album = album;
    library_[idx].genre = genre;
    if (durationSec > 0) library_[idx].durationSec = durationSec;
    if (!audioFile.empty()) library_[idx].audioFile = audioFile;

    if (oldTitle != title) {
        titleIndex_.remove(oldTitle, songId);
        titleIndex_.insert(title, songId);
    }
    return true;
}

bool SoundSpaceEngine::upgradeSongStream(int songId,
                                         const std::string& streamUrl,
                                         const std::string& artworkUrl,
                                         int durationSec) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;
    if (!streamUrl.empty()) library_[idx].streamUrl = streamUrl;
    if (!artworkUrl.empty()) library_[idx].artworkUrl = artworkUrl;
    if (durationSec > 0) library_[idx].durationSec = durationSec;
    return true;
}

bool SoundSpaceEngine::removeSong(int songId) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;

    std::string oldTitle = library_[idx].title;
    library_.removeAt(idx);
    titleIndex_.remove(oldTitle, songId);

    for (int i = 0; i < playlists_.size(); ++i) {
        playlists_[i].removeAllOccurrences(songId);
    }
    regularQueue_.removeAll(songId);
    priorityQueue_.removeAllByValue(songId);
    historyStack_.removeAll(songId);

    if (currentSongId_ == songId) {
        currentSongId_ = library_.empty() ? -1 : library_[0].id;
        isPlaying_ = false;
    }
    rebuildRepeatRing();
    if (shuffleEnabled_) {
        rebuildShuffleOrder(currentSongId_);
    }
    return true;
}

bool SoundSpaceEngine::toggleLikeSong(int songId) {
    int idx = findSongIndexById(songId);
    if (idx == -1) return false;
    library_[idx].liked = !library_[idx].liked;
    return true;
}

const Song* SoundSpaceEngine::getSongById(int songId) const {
    int idx = findSongIndexById(songId);
    if (idx == -1) return nullptr;
    return &library_[idx];
}

LibrarySortResult SoundSpaceEngine::sortLibrary(const std::string& field,
                                                const std::string& algorithm,
                                                bool ascending,
                                                bool persistOrder) {
    LibrarySortResult res;
    res.field = field;
    res.ascending = ascending;

    if (algorithm == "bst" && field == "title") {
        double startUs = dsa::getHighResTimeUs();
        dsa::DynamicArray<int> orderedIds = titleIndex_.inOrderTraversal();
        dsa::DynamicArray<Song> orderedSongs(orderedIds.size());
        if (ascending) {
            for (int i = 0; i < orderedIds.size(); ++i) {
                const Song* s = getSongById(orderedIds[i]);
                if (s) orderedSongs.pushBack(*s);
            }
        } else {
            for (int i = orderedIds.size() - 1; i >= 0; --i) {
                const Song* s = getSongById(orderedIds[i]);
                if (s) orderedSongs.pushBack(*s);
            }
        }
        res.stats.algorithm = "BST In-Order Traversal";
        res.stats.elapsedUs = dsa::getHighResTimeUs() - startUs;
        res.stats.comparisons = orderedIds.size();
        res.stats.writes = orderedIds.size();
        res.stats.itemCount = orderedSongs.size();
        res.songs = orderedSongs;
        if (persistOrder) {
            library_ = orderedSongs;
            if (activePlaylistId_ == -1) rebuildRepeatRing();
        }
        return res;
    }

    dsa::DynamicArray<Song> copy = library_;
    SongFieldComparator comp(field, ascending);

    if (algorithm == "insertion") {
        res.stats = dsa::insertionSort(copy, comp);
    } else if (algorithm == "bubble") {
        res.stats = dsa::bubbleSort(copy, comp);
    } else {
        res.stats = dsa::mergeSort(copy, comp);
    }
    res.songs = copy;

    if (persistOrder) {
        library_ = copy;
        if (activePlaylistId_ == -1) rebuildRepeatRing();
    }
    return res;
}

LibrarySearchResult SoundSpaceEngine::searchLibrary(const std::string& query,
                                                    const std::string& field,
                                                    const std::string& mode) const {
    LibrarySearchResult res;
    res.field = field;
    res.totalScanned = library_.size();

    if (query.empty()) {
        res.algorithm = (mode == "bst") ? "BST In-Order" : (mode == "binary" ? "Binary Search" : "Linear Search");
        res.songs = library_;
        return res;
    }

    if (mode == "bst") {
        res.algorithm = "BST Title Index";
        res.field = "title";
        double startUs = dsa::getHighResTimeUs();
        long long comps = 0;
        dsa::DynamicArray<int> matchedIds = titleIndex_.searchExact(query, comps);
        res.elapsedUs = dsa::getHighResTimeUs() - startUs;
        res.comparisons = comps;
        for (int i = 0; i < matchedIds.size(); ++i) {
            const Song* s = getSongById(matchedIds[i]);
            if (s) res.songs.pushBack(*s);
        }
        return res;
    }

    if (mode == "binary") {
        std::string targetField = (field == "all" || field.empty()) ? "title" : field;
        res.field = targetField;
        // Sort a working copy first via Merge Sort so Binary Search precondition holds
        dsa::DynamicArray<Song> sortedCopy = library_;
        dsa::mergeSort(sortedCopy, SongFieldComparator(targetField, true));

        dsa::SearchStats stats = dsa::binarySearchExact(sortedCopy, query, [&](const Song& s) {
            return s.fieldLower(targetField);
        });
        res.algorithm = stats.algorithm;
        res.elapsedUs = stats.elapsedUs;
        res.comparisons = stats.comparisons;
        for (int i = 0; i < stats.matchedIndices.size(); ++i) {
            res.songs.pushBack(sortedCopy[stats.matchedIndices[i]]);
        }
        return res;
    }

    // Default: Linear Search for partial-text substring queries across fields
    std::string needleLower = dsa::toLowerCopy(query);
    dsa::SearchStats stats = dsa::linearSearchPartial(library_, [&](const Song& s) {
        if (field == "title")  return containsSubstringLower(s.title, needleLower);
        if (field == "artist") return containsSubstringLower(s.artist, needleLower);
        if (field == "album")  return containsSubstringLower(s.album, needleLower);
        if (field == "genre")  return containsSubstringLower(s.genre, needleLower);
        return containsSubstringLower(s.title, needleLower) ||
               containsSubstringLower(s.artist, needleLower) ||
               containsSubstringLower(s.album, needleLower) ||
               containsSubstringLower(s.genre, needleLower);
    });
    res.algorithm = stats.algorithm;
    res.elapsedUs = stats.elapsedUs;
    res.comparisons = stats.comparisons;
    for (int i = 0; i < stats.matchedIndices.size(); ++i) {
        res.songs.pushBack(library_[stats.matchedIndices[i]]);
    }
    return res;
}

Playlist SoundSpaceEngine::createPlaylist(const std::string& name,
                                          const std::string& description,
                                          const std::string& accentColor) {
    int id = nextPlaylistId_++;
    std::string color = accentColor.empty() ? pickColorForId(id + 3) : accentColor;
    Playlist pl(id, name, description, color);
    playlists_.pushBack(pl);
    return pl;
}

bool SoundSpaceEngine::deletePlaylist(int playlistId) {
    int idx = findPlaylistIndexById(playlistId);
    if (idx == -1) return false;
    playlists_.removeAt(idx);
    if (activePlaylistId_ == playlistId) {
        activePlaylistId_ = -1;
        rebuildRepeatRing();
    }
    return true;
}

bool SoundSpaceEngine::renamePlaylist(int playlistId, const std::string& name, const std::string& description) {
    int idx = findPlaylistIndexById(playlistId);
    if (idx == -1) return false;
    playlists_[idx].setName(name);
    playlists_[idx].setDescription(description);
    return true;
}

bool SoundSpaceEngine::addSongToPlaylist(int playlistId, int songId, int insertIndex, bool recordUndo) {
    int pIdx = findPlaylistIndexById(playlistId);
    int sIdx = findSongIndexById(songId);
    if (pIdx == -1 || sIdx == -1) return false;

    Playlist& pl = playlists_[pIdx];
    int targetIdx = (insertIndex < 0 || insertIndex > pl.size()) ? pl.size() : insertIndex;
    pl.insertSongAt(targetIdx, songId);

    if (recordUndo) {
        EditAction action;
        action.type = EditActionType::PLAYLIST_ADD_SONG;
        action.playlistId = playlistId;
        action.songId = songId;
        action.indexA = targetIdx;
        action.label = "Added \"" + library_[sIdx].title + "\" to " + pl.name();
        undoStack_.push(action);
    }

    if (activePlaylistId_ == playlistId) {
        rebuildRepeatRing();
    }
    return true;
}

bool SoundSpaceEngine::removeSongFromPlaylist(int playlistId, int trackIndex, bool recordUndo) {
    int pIdx = findPlaylistIndexById(playlistId);
    if (pIdx == -1) return false;

    Playlist& pl = playlists_[pIdx];
    if (trackIndex < 0 || trackIndex >= pl.size()) return false;

    int removedSongId = pl.removeSongAt(trackIndex);
    if (recordUndo) {
        const Song* s = getSongById(removedSongId);
        EditAction action;
        action.type = EditActionType::PLAYLIST_REMOVE_SONG;
        action.playlistId = playlistId;
        action.songId = removedSongId;
        action.indexA = trackIndex;
        action.label = "Removed \"" + (s ? s->title : std::string("Track")) + "\" from " + pl.name();
        undoStack_.push(action);
    }

    if (activePlaylistId_ == playlistId) {
        rebuildRepeatRing();
    }
    return true;
}

bool SoundSpaceEngine::reorderPlaylistSong(int playlistId, int fromIndex, int toIndex, bool recordUndo) {
    int pIdx = findPlaylistIndexById(playlistId);
    if (pIdx == -1) return false;

    Playlist& pl = playlists_[pIdx];
    if (!pl.reorderSong(fromIndex, toIndex)) return false;

    if (recordUndo && fromIndex != toIndex) {
        EditAction action;
        action.type = EditActionType::PLAYLIST_REORDER_SONG;
        action.playlistId = playlistId;
        action.indexA = fromIndex;
        action.indexB = toIndex;
        std::ostringstream oss;
        oss << "Reordered " << pl.name() << " (#" << (fromIndex + 1) << " -> #" << (toIndex + 1) << ")";
        action.label = oss.str();
        undoStack_.push(action);
    }

    if (activePlaylistId_ == playlistId) {
        rebuildRepeatRing();
    }
    return true;
}

const Playlist* SoundSpaceEngine::getPlaylistById(int playlistId) const {
    int idx = findPlaylistIndexById(playlistId);
    if (idx == -1) return nullptr;
    return &playlists_[idx];
}

bool SoundSpaceEngine::enqueueRegular(int songId, bool recordUndo) {
    int sIdx = findSongIndexById(songId);
    if (sIdx == -1) return false;

    int pos = regularQueue_.size();
    regularQueue_.enqueue(songId);

    if (recordUndo) {
        EditAction action;
        action.type = EditActionType::QUEUE_ENQUEUE;
        action.songId = songId;
        action.indexA = pos;
        action.label = "Queued \"" + library_[sIdx].title + "\"";
        undoStack_.push(action);
    }
    return true;
}

bool SoundSpaceEngine::removeRegularQueueAt(int index, bool recordUndo) {
    if (index < 0 || index >= regularQueue_.size()) return false;
    int removedId = regularQueue_.removeAt(index);

    if (recordUndo) {
        const Song* s = getSongById(removedId);
        EditAction action;
        action.type = EditActionType::QUEUE_REMOVE;
        action.songId = removedId;
        action.indexA = index;
        action.label = "Removed \"" + (s ? s->title : std::string("Track")) + "\" from Queue";
        undoStack_.push(action);
    }
    return true;
}

bool SoundSpaceEngine::reorderRegularQueue(int fromIndex, int toIndex, bool recordUndo) {
    if (!regularQueue_.reorder(fromIndex, toIndex)) return false;

    if (recordUndo && fromIndex != toIndex) {
        EditAction action;
        action.type = EditActionType::QUEUE_REORDER;
        action.indexA = fromIndex;
        action.indexB = toIndex;
        std::ostringstream oss;
        oss << "Reordered Queue (#" << (fromIndex + 1) << " -> #" << (toIndex + 1) << ")";
        action.label = oss.str();
        undoStack_.push(action);
    }
    return true;
}

void SoundSpaceEngine::clearRegularQueue() {
    regularQueue_.clear();
}

bool SoundSpaceEngine::enqueuePriority(int songId, int priority, bool recordUndo) {
    int sIdx = findSongIndexById(songId);
    if (sIdx == -1) return false;

    int clampedP = priority;
    if (clampedP < 1) clampedP = 1;
    if (clampedP > 5) clampedP = 5;

    priorityQueue_.push(songId, clampedP);

    if (recordUndo) {
        // Locate newly inserted item's max sequence number
        dsa::DynamicArray<dsa::PriorityQueue<int>::Item> heapItems = priorityQueue_.toHeapArray();
        unsigned long long maxSeq = 0;
        for (int i = 0; i < heapItems.size(); ++i) {
            if (heapItems[i].seq > maxSeq) maxSeq = heapItems[i].seq;
        }
        EditAction action;
        action.type = EditActionType::PRIORITY_ENQUEUE;
        action.songId = songId;
        action.priority = clampedP;
        action.seq = maxSeq;
        std::ostringstream oss;
        oss << "Priority P" << clampedP << " \"" << library_[sIdx].title << "\"";
        action.label = oss.str();
        undoStack_.push(action);
    }
    return true;
}

bool SoundSpaceEngine::removePriorityAtHeapIndex(int heapIndex, bool recordUndo) {
    if (heapIndex < 0 || heapIndex >= priorityQueue_.size()) return false;
    dsa::PriorityQueue<int>::Item removed = priorityQueue_.removeAtHeapIndex(heapIndex);

    if (recordUndo) {
        const Song* s = getSongById(removed.value);
        EditAction action;
        action.type = EditActionType::PRIORITY_REMOVE;
        action.songId = removed.value;
        action.priority = removed.priority;
        action.seq = removed.seq;
        action.label = "Removed \"" + (s ? s->title : std::string("Track")) + "\" from Priority Heap";
        undoStack_.push(action);
    }
    return true;
}

void SoundSpaceEngine::clearPriorityQueue() {
    priorityQueue_.clear();
}

bool SoundSpaceEngine::undoLastEdit(std::string& undoneDescription) {
    if (undoStack_.empty()) {
        undoneDescription = "Nothing to undo";
        return false;
    }

    EditAction action = undoStack_.pop();
    undoneDescription = action.label;

    switch (action.type) {
        case EditActionType::PLAYLIST_ADD_SONG: {
            int pIdx = findPlaylistIndexById(action.playlistId);
            if (pIdx != -1 && action.indexA >= 0 && action.indexA < playlists_[pIdx].size()) {
                playlists_[pIdx].removeSongAt(action.indexA);
                if (activePlaylistId_ == action.playlistId) rebuildRepeatRing();
            }
            return true;
        }
        case EditActionType::PLAYLIST_REMOVE_SONG: {
            int pIdx = findPlaylistIndexById(action.playlistId);
            if (pIdx != -1 && findSongIndexById(action.songId) != -1) {
                int idx = action.indexA;
                if (idx < 0) idx = 0;
                if (idx > playlists_[pIdx].size()) idx = playlists_[pIdx].size();
                playlists_[pIdx].insertSongAt(idx, action.songId);
                if (activePlaylistId_ == action.playlistId) rebuildRepeatRing();
            }
            return true;
        }
        case EditActionType::PLAYLIST_REORDER_SONG: {
            int pIdx = findPlaylistIndexById(action.playlistId);
            if (pIdx != -1) {
                playlists_[pIdx].reorderSong(action.indexB, action.indexA);
                if (activePlaylistId_ == action.playlistId) rebuildRepeatRing();
            }
            return true;
        }
        case EditActionType::QUEUE_ENQUEUE: {
            if (action.indexA >= 0 && action.indexA < regularQueue_.size()) {
                regularQueue_.removeAt(action.indexA);
            } else if (!regularQueue_.empty()) {
                regularQueue_.removeAt(regularQueue_.size() - 1);
            }
            return true;
        }
        case EditActionType::QUEUE_REMOVE: {
            if (findSongIndexById(action.songId) != -1) {
                int idx = action.indexA;
                if (idx < 0) idx = 0;
                if (idx > regularQueue_.size()) idx = regularQueue_.size();
                regularQueue_.insertAt(idx, action.songId);
            }
            return true;
        }
        case EditActionType::QUEUE_REORDER: {
            regularQueue_.reorder(action.indexB, action.indexA);
            return true;
        }
        case EditActionType::PRIORITY_ENQUEUE: {
            priorityQueue_.removeBySeq(action.seq);
            return true;
        }
        case EditActionType::PRIORITY_REMOVE: {
            if (findSongIndexById(action.songId) != -1) {
                priorityQueue_.pushWithSeq(action.songId, action.priority, action.seq);
            }
            return true;
        }
    }
    return false;
}

bool SoundSpaceEngine::playSong(int songId, int playlistContextId) {
    int sIdx = findSongIndexById(songId);
    if (sIdx == -1) return false;

    if (currentSongId_ > 0 && currentSongId_ != songId) {
        recordCurrentInHistory();
    }

    bool contextChanged = (playlistContextId != -2 && playlistContextId != activePlaylistId_);
    if (playlistContextId != -2) {
        activePlaylistId_ = playlistContextId;
    }

    currentSongId_ = songId;
    isPlaying_ = true;
    library_[sIdx].playCount++;
    lastPlaybackSource_ = (activePlaylistId_ > 0) ? "playlist_dll" : "library";

    if (contextChanged || repeatAllRing_.empty()) {
        rebuildRepeatRing();
    } else {
        repeatAllRing_.setCursorByValue(currentSongId_);
    }

    if (shuffleEnabled_) {
        if (contextChanged || shuffleOrder_.empty()) {
            rebuildShuffleOrder(currentSongId_);
        } else {
            for (int i = 0; i < shuffleOrder_.size(); ++i) {
                if (shuffleOrder_[i] == currentSongId_) {
                    shufflePos_ = i;
                    break;
                }
            }
        }
    }
    return true;
}

bool SoundSpaceEngine::playPlaylist(int playlistId, int startIndex) {
    int pIdx = findPlaylistIndexById(playlistId);
    if (pIdx == -1 || playlists_[pIdx].empty()) return false;

    int safeIdx = startIndex;
    if (safeIdx < 0 || safeIdx >= playlists_[pIdx].size()) safeIdx = 0;

    int songId = playlists_[pIdx].getSongAt(safeIdx);
    return playSong(songId, playlistId);
}

void SoundSpaceEngine::togglePlayPause() {
    if (currentSongId_ <= 0) {
        if (!library_.empty()) {
            playSong(library_[0].id, -1);
        }
        return;
    }
    isPlaying_ = !isPlaying_;
}

void SoundSpaceEngine::setPlaying(bool playing) {
    if (playing && currentSongId_ <= 0 && !library_.empty()) {
        playSong(library_[0].id, -1);
        return;
    }
    isPlaying_ = playing;
}

bool SoundSpaceEngine::nextTrack(bool autoEnded) {
    if (library_.empty()) return false;

    // 1. Repeat One on automatic track end
    if (autoEnded && repeatMode_ == RepeatMode::ONE && currentSongId_ > 0) {
        int sIdx = findSongIndexById(currentSongId_);
        if (sIdx != -1) {
            library_[sIdx].playCount++;
            isPlaying_ = true;
            lastPlaybackSource_ = "repeat_one";
            return true;
        }
    }

    // 2. Priority Queue (Max-Heap) always takes precedence over regular queue
    while (!priorityQueue_.empty()) {
        dsa::PriorityQueue<int>::Item item = priorityQueue_.pop();
        int sIdx = findSongIndexById(item.value);
        if (sIdx != -1) {
            recordCurrentInHistory();
            currentSongId_ = item.value;
            isPlaying_ = true;
            library_[sIdx].playCount++;
            lastPlaybackSource_ = "priority_queue";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }

    // 3. Regular FIFO Queue
    while (!regularQueue_.empty()) {
        int nextId = regularQueue_.dequeue();
        int sIdx = findSongIndexById(nextId);
        if (sIdx != -1) {
            recordCurrentInHistory();
            currentSongId_ = nextId;
            isPlaying_ = true;
            library_[sIdx].playCount++;
            lastPlaybackSource_ = "regular_queue";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }

    // 4. Shuffle Mode
    if (shuffleEnabled_) {
        if (shuffleOrder_.empty()) {
            rebuildShuffleOrder(currentSongId_);
        }
        if (!shuffleOrder_.empty()) {
            if (shufflePos_ + 1 < shuffleOrder_.size()) {
                recordCurrentInHistory();
                ++shufflePos_;
                currentSongId_ = shuffleOrder_[shufflePos_];
                int sIdx = findSongIndexById(currentSongId_);
                if (sIdx != -1) library_[sIdx].playCount++;
                isPlaying_ = true;
                lastPlaybackSource_ = "shuffle";
                repeatAllRing_.setCursorByValue(currentSongId_);
                return true;
            } else if (repeatMode_ == RepeatMode::ALL) {
                recordCurrentInHistory();
                rebuildShuffleOrder(-1);
                shufflePos_ = 0;
                currentSongId_ = shuffleOrder_[0];
                int sIdx = findSongIndexById(currentSongId_);
                if (sIdx != -1) library_[sIdx].playCount++;
                isPlaying_ = true;
                lastPlaybackSource_ = "circular_repeat";
                repeatAllRing_.setCursorByValue(currentSongId_);
                return true;
            } else {
                isPlaying_ = false;
                return false;
            }
        }
    }

    // 5. Repeat-All via Circular Linked List (last song seamlessly links back to first)
    if (repeatMode_ == RepeatMode::ALL) {
        if (repeatAllRing_.empty()) rebuildRepeatRing();
        if (!repeatAllRing_.empty()) {
            recordCurrentInHistory();
            if (currentSongId_ > 0) {
                repeatAllRing_.setCursorByValue(currentSongId_);
            }
            int nextId = repeatAllRing_.advance();
            currentSongId_ = nextId;
            int sIdx = findSongIndexById(currentSongId_);
            if (sIdx != -1) library_[sIdx].playCount++;
            isPlaying_ = true;
            lastPlaybackSource_ = "circular_repeat";
            return true;
        }
    }

    // 6. Standard sequential next in active Doubly Linked List playlist or Library
    int nextId = resolveNextLinearSongId();
    if (nextId > 0) {
        recordCurrentInHistory();
        currentSongId_ = nextId;
        int sIdx = findSongIndexById(currentSongId_);
        if (sIdx != -1) library_[sIdx].playCount++;
        isPlaying_ = true;
        lastPlaybackSource_ = (activePlaylistId_ > 0) ? "playlist_dll" : "library";
        repeatAllRing_.setCursorByValue(currentSongId_);
        return true;
    }

    isPlaying_ = false;
    return false;
}

bool SoundSpaceEngine::previousTrack() {
    // 1. Pop from Playback History Stack
    while (!historyStack_.empty()) {
        int prevId = historyStack_.pop();
        int sIdx = findSongIndexById(prevId);
        if (sIdx != -1) {
            currentSongId_ = prevId;
            isPlaying_ = true;
            lastPlaybackSource_ = "history_stack";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }

    // 2. Fallback: previous node in active Doubly Linked List playlist or library
    if (activePlaylistId_ > 0) {
        int pIdx = findPlaylistIndexById(activePlaylistId_);
        if (pIdx != -1 && !playlists_[pIdx].empty()) {
            int idx = playlists_[pIdx].indexOf(currentSongId_);
            if (idx > 0) {
                currentSongId_ = playlists_[pIdx].getSongAt(idx - 1);
                isPlaying_ = true;
                lastPlaybackSource_ = "playlist_dll";
                repeatAllRing_.setCursorByValue(currentSongId_);
                return true;
            }
        }
    } else if (!library_.empty()) {
        int idx = findSongIndexById(currentSongId_);
        if (idx > 0) {
            currentSongId_ = library_[idx - 1].id;
            isPlaying_ = true;
            lastPlaybackSource_ = "library";
            repeatAllRing_.setCursorByValue(currentSongId_);
            return true;
        }
    }
    return false;
}

void SoundSpaceEngine::toggleShuffle() {
    setShuffle(!shuffleEnabled_);
}

void SoundSpaceEngine::setShuffle(bool enabled) {
    shuffleEnabled_ = enabled;
    if (shuffleEnabled_) {
        rebuildShuffleOrder(currentSongId_);
    } else {
        shuffleOrder_.clear();
        shufflePos_ = -1;
    }
}

void SoundSpaceEngine::cycleRepeatMode() {
    if (repeatMode_ == RepeatMode::OFF) {
        setRepeatMode(RepeatMode::ALL);
    } else if (repeatMode_ == RepeatMode::ALL) {
        setRepeatMode(RepeatMode::ONE);
    } else {
        setRepeatMode(RepeatMode::OFF);
    }
}

void SoundSpaceEngine::setRepeatMode(RepeatMode mode) {
    repeatMode_ = mode;
    if (repeatMode_ == RepeatMode::ALL) {
        rebuildRepeatRing();
    }
}

std::string SoundSpaceEngine::repeatModeString() const {
    switch (repeatMode_) {
        case RepeatMode::OFF: return "off";
        case RepeatMode::ALL: return "all";
        case RepeatMode::ONE: return "one";
    }
    return "off";
}

void SoundSpaceEngine::resetAll() {
    library_.clear();
    titleIndex_.clear();
    playlists_.clear();
    repeatAllRing_.clear();
    regularQueue_.clear();
    priorityQueue_.clear();
    historyStack_.clear();
    undoStack_.clear();
    shuffleOrder_.clear();
    shufflePos_ = -1;
    nextSongId_ = 1;
    nextPlaylistId_ = 1;
    currentSongId_ = -1;
    activePlaylistId_ = -1;
    isPlaying_ = false;
    shuffleEnabled_ = false;
    repeatMode_ = RepeatMode::OFF;
    lastPlaybackSource_ = "library";
}

void SoundSpaceEngine::restoreSongDirect(const Song& song) {
    library_.pushBack(song);
    titleIndex_.insert(song.title, song.id);
    if (song.id >= nextSongId_) {
        nextSongId_ = song.id + 1;
    }
}

void SoundSpaceEngine::restorePlaylistDirect(const Playlist& playlist) {
    playlists_.pushBack(playlist);
    if (playlist.id() >= nextPlaylistId_) {
        nextPlaylistId_ = playlist.id() + 1;
    }
}

void SoundSpaceEngine::restoreRegularQueueItem(int songId) {
    if (findSongIndexById(songId) != -1) {
        regularQueue_.enqueue(songId);
    }
}

void SoundSpaceEngine::restorePriorityQueueItem(int songId, int priority, unsigned long long seq) {
    if (findSongIndexById(songId) != -1) {
        priorityQueue_.pushWithSeq(songId, priority, seq);
    }
}

void SoundSpaceEngine::finalizeRestore(int currentSongId, int activePlaylistId, bool shuffle, RepeatMode repeat) {
    currentSongId_ = (findSongIndexById(currentSongId) != -1)
                         ? currentSongId
                         : (library_.empty() ? -1 : library_[0].id);
    activePlaylistId_ = (findPlaylistIndexById(activePlaylistId) != -1) ? activePlaylistId : -1;
    shuffleEnabled_ = shuffle;
    repeatMode_ = repeat;
    isPlaying_ = false;
    rebuildRepeatRing();
    if (shuffleEnabled_) {
        rebuildShuffleOrder(currentSongId_);
    }
}

} // namespace core
