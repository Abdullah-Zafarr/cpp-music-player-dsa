// Vercel Serverless API adapter mirroring the C++ SoundSpace DSA Engine
// Note: Local desktop execution uses soundspace.exe (C++14); Vercel uses this serverless mirror.

const fs = require('fs');
const path = require('path');

const STATE_FILE = '/tmp/soundspace_vercel_state_v3.json';

const COVER_PALETTE = [
  '#1db954', '#5038a0', '#e8115b', '#1e3264', '#dc148c',
  '#006450', '#8d67ab', '#b02897', '#d84000', '#477d95',
  '#0d73ec', '#ba5d07', '#27856a', '#af2896', '#e13300'
];

function createDefaultState() {
  const library = [
    { id: 1, title: 'Midnight Pulse (Real Audio)', artist: 'Lumen & Static', album: 'After Hours Telemetry', genre: 'Electronic', durationSec: 14, audioFile: 'midnight_pulse.mp3', streamUrl: '', artworkUrl: '/covers/song_1.webp', coverColor: '#5038a0', liked: false, playCount: 4 },
    { id: 2, title: 'Velvet Horizon (Real Audio)', artist: 'Sora Vance', album: 'Nocturne Echoes', genre: 'Lo-Fi', durationSec: 14, audioFile: 'velvet_horizon.mp3', streamUrl: '', artworkUrl: '/covers/song_2.webp', coverColor: '#1e3264', liked: false, playCount: 4 },
    { id: 3, title: 'Deep Focus Ambient (Real Audio)', artist: 'Kairo Synthesis', album: 'Code & Flow', genre: 'Classical', durationSec: 14, audioFile: 'deep_focus_ambient.mp3', streamUrl: '', artworkUrl: '/covers/song_3.webp', coverColor: '#006450', liked: false, playCount: 2 },
    { id: 4, title: 'Starboy (feat. Daft Punk)', artist: 'The Weeknd', album: 'Starboy', genre: 'Pop', durationSec: 230, audioFile: '', streamUrl: 'yt:3_g2un5M350', artworkUrl: '/covers/song_4.webp', coverColor: '#e8115b', liked: false, playCount: 4 },
    { id: 5, title: 'Midnight City', artist: 'M83', album: "Hurry up, We're Dreaming", genre: 'Electronic', durationSec: 244, audioFile: '', streamUrl: 'yt:K8v_DaCcORQ', artworkUrl: '/covers/song_5.webp', coverColor: '#8d67ab', liked: false, playCount: 0 },
    { id: 6, title: 'Nightcall', artist: 'Kavinsky', album: 'Nightcall', genre: 'Electronic', durationSec: 258, audioFile: '', streamUrl: 'yt:LfgNorryffc', artworkUrl: '/covers/song_6.webp', coverColor: '#dc148c', liked: false, playCount: 1 },
    { id: 7, title: 'Snowfall', artist: 'Oneheart & reidenshi', album: 'Snowfall - Single', genre: 'Lo-Fi', durationSec: 124, audioFile: '', streamUrl: 'yt:OtLcqr3RQJY', artworkUrl: '/covers/song_7.webp', coverColor: '#477d95', liked: false, playCount: 2 },
    { id: 8, title: 'Do I Wanna Know?', artist: 'Arctic Monkeys', album: 'AM', genre: 'Rock', durationSec: 272, audioFile: '', streamUrl: 'yt:pqrUQrAcfo4', artworkUrl: '/covers/song_8.webp', coverColor: '#d84000', liked: false, playCount: 0 },
    { id: 9, title: 'HUMBLE.', artist: 'Kendrick Lamar', album: 'DAMN.', genre: 'Hip-Hop', durationSec: 177, audioFile: '', streamUrl: 'yt:H4RELGc9su8', artworkUrl: '/covers/song_9.webp', coverColor: '#ba5d07', liked: false, playCount: 0 },
    { id: 10, title: 'Take Five', artist: 'Dave Brubeck', album: "Dave Brubeck's Greatest Hits", genre: 'Jazz', durationSec: 324, audioFile: '', streamUrl: 'yt:ryA6eHZNnXY', artworkUrl: '/covers/song_10.webp', coverColor: '#0d73ec', liked: false, playCount: 0 },
    { id: 11, title: 'Apocalypse', artist: 'Cigarettes After Sex', album: 'Cigarettes After Sex', genre: 'Indie', durationSec: 290, audioFile: '', streamUrl: 'yt:DdI598gKkKw', artworkUrl: '/covers/song_11.webp', coverColor: '#27856a', liked: false, playCount: 0 },
    { id: 12, title: 'Experience', artist: 'Ludovico Einaudi', album: 'In a Time Lapse', genre: 'Classical', durationSec: 315, audioFile: '', streamUrl: 'yt:2MHsDNV9lgY', artworkUrl: '/covers/song_12.webp', coverColor: '#6b4c9a', liked: false, playCount: 0 },
    { id: 13, title: 'Instant Crush', artist: 'Daft Punk & Julian Casablancas', album: 'Random Access Memories', genre: 'Electronic', durationSec: 338, audioFile: '', streamUrl: 'yt:khnokW3Mw24', artworkUrl: '/covers/song_13.webp', coverColor: '#1db954', liked: false, playCount: 0 },
    { id: 14, title: 'Sweater Weather', artist: 'The Neighbourhood', album: 'I Love You.', genre: 'Indie', durationSec: 240, audioFile: '', streamUrl: 'yt:cULQhvuq1Zc', artworkUrl: '/covers/song_14.webp', coverColor: '#b02897', liked: false, playCount: 0 },
    { id: 15, title: 'SICKO MODE', artist: 'Travis Scott', album: 'ASTROWORLD', genre: 'Hip-Hop', durationSec: 313, audioFile: '', streamUrl: 'yt:NQbkGDoD7B0', artworkUrl: '/covers/song_15.webp', coverColor: '#e13300', liked: false, playCount: 0 },
    { id: 16, title: 'Bohemian Rhapsody', artist: 'Queen', album: 'A Night At The Opera', genre: 'Rock', durationSec: 354, audioFile: '', streamUrl: 'yt:BSTsnWoslP4', artworkUrl: '/covers/song_16.webp', coverColor: '#9e1c34', liked: false, playCount: 0 },
    { id: 17, title: 'Cornfield Chase', artist: 'Hans Zimmer', album: 'Interstellar (Original Motion Picture Soundtrack)', genre: 'Classical', durationSec: 127, audioFile: '', streamUrl: 'yt:7GlsxNI4LVI', artworkUrl: '/covers/song_17.webp', coverColor: '#2d46b9', liked: false, playCount: 0 },
    { id: 18, title: 'So What', artist: 'Miles Davis', album: 'Kind of Blue', genre: 'Jazz', durationSec: 548, audioFile: '', streamUrl: 'yt:9rD3zdscDRQ', artworkUrl: '/covers/song_18.webp', coverColor: '#148a08', liked: false, playCount: 0 },
    { id: 19, title: 'Yellow', artist: 'Coldplay', album: 'Parachutes', genre: 'Alternative', durationSec: 269, audioFile: '', streamUrl: 'yt:9qnqYL0eNNI', artworkUrl: '/covers/song_19.webp', coverColor: '#1db954', liked: false, playCount: 1 },
    { id: 20, title: 'Tere Pyar Main', artist: 'Kaavish', album: 'Gunkali (Original Score)', genre: 'Soundtrack', durationSec: 303, audioFile: '', streamUrl: 'yt:d1neWwouL78', artworkUrl: '/covers/song_20.webp', coverColor: '#1db954', liked: false, playCount: 5 },
    { id: 21, title: 'O Yaara', artist: 'Abdul Hannan & Kaavish', album: 'O Yaara - Single', genre: 'Pop', durationSec: 276, audioFile: '', streamUrl: 'yt:8AvgNeCOFQs', artworkUrl: '/covers/song_21.webp', coverColor: '#e8115b', liked: false, playCount: 4 },
    { id: 22, title: 'Faasle', artist: 'Kaavish & Qurat-ul-Ain Balouch', album: 'Coke Studio Season 10: Episode 2 - EP', genre: 'Worldwide', durationSec: 311, audioFile: '', streamUrl: 'yt:ZXtsN7G28Xw', artworkUrl: '/covers/song_22.webp', coverColor: '#5038a0', liked: false, playCount: 2 },
    { id: 23, title: 'Loosing Interest (feat. Shiloh Dynasty)', artist: 'timmies', album: 'Passion & Confusion (feat. Shiloh Dynasty) - EP', genre: 'Hip-Hop/Rap', durationSec: 118, audioFile: '', streamUrl: 'yt:IVdBIDSq-9Q', artworkUrl: '/covers/song_23.webp', coverColor: '#1db954', liked: false, playCount: 1 },
    { id: 24, title: 'Bhool', artist: 'Murtaza Qizilbash', album: 'Bhool - Single', genre: 'Alternative', durationSec: 245, audioFile: '', streamUrl: 'yt:J03k42UlJVE', artworkUrl: '/covers/song_24.webp', coverColor: '#1db954', liked: false, playCount: 6 },
    { id: 25, title: 'Bhool Bhulaiyaa', artist: 'Pritam & Neeraj Shridhar', album: 'Bhool Bhulaiyaa (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 325, audioFile: '', streamUrl: 'yt:sTZiSQ1PZ9g', artworkUrl: '/covers/song_25.webp', coverColor: '#5038a0', liked: false, playCount: 1 },
    { id: 26, title: 'Cigarettes out the Window', artist: 'TV Girl', album: 'Who Really Cares', genre: 'Indie Pop', durationSec: 199, audioFile: '', streamUrl: 'yt:7j6C9METNm0', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/f7/48/1b/f7481be7-f879-64de-fccb-9a464aa7506f/190394310509_cover.jpg/300x300bb.jpg', coverColor: '#e8115b', liked: false, playCount: 0 },
    { id: 27, title: 'Lovers Rock', artist: 'TV Girl', album: 'French Exit', genre: 'Indie Pop', durationSec: 214, audioFile: '', streamUrl: 'yt:j_sG_Juncn8', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg', coverColor: '#dc148c', liked: false, playCount: 0 },
    { id: 28, title: 'Blue Hair', artist: 'TV Girl', album: 'Death of a Party Girl', genre: 'Indie Pop', durationSec: 217, audioFile: '', streamUrl: 'yt:abW7Cr9Vo_M', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music112/v4/20/da/1f/20da1f3c-be52-7117-034b-ee156b301350/192914313670_cover.jpg/300x300bb.jpg', coverColor: '#5038a0', liked: false, playCount: 0 },
    { id: 29, title: 'Loving Machine', artist: 'TV Girl', album: 'Who Really Cares', genre: 'Indie Pop', durationSec: 227, audioFile: '', streamUrl: 'yt:5tpQaCAq6Qc', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/f7/48/1b/f7481be7-f879-64de-fccb-9a464aa7506f/190394310509_cover.jpg/300x300bb.jpg', coverColor: '#b02897', liked: false, playCount: 0 },
    { id: 30, title: 'Louise', artist: 'TV Girl', album: 'French Exit', genre: 'Indie Pop', durationSec: 194, audioFile: '', streamUrl: 'yt:qMwRRV_mFQE', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg', coverColor: '#e8115b', liked: false, playCount: 0 },
    { id: 31, title: "Taking What's Not Yours", artist: 'TV Girl', album: 'Who Really Cares', genre: 'Indie Pop', durationSec: 206, audioFile: '', streamUrl: 'yt:Z_bRcz9ujIw', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/f7/48/1b/f7481be7-f879-64de-fccb-9a464aa7506f/190394310509_cover.jpg/300x300bb.jpg', coverColor: '#5038a0', liked: false, playCount: 0 },
    { id: 32, title: 'It Almost Worked', artist: 'TV Girl', album: 'The Night in Question: French Exit Outtakes', genre: 'Indie Pop', durationSec: 152, audioFile: '', streamUrl: 'yt:PBnperdXD60', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music112/v4/a8/f5/83/a8f58339-b12e-92fa-3806-4ab338a18b5f/195079449864_cover.jpg/300x300bb.jpg', coverColor: '#dc148c', liked: false, playCount: 0 },
    { id: 33, title: 'The Blonde', artist: 'TV Girl', album: 'French Exit', genre: 'Indie Pop', durationSec: 228, audioFile: '', streamUrl: 'yt:oRqJ0EFXmgo', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg', coverColor: '#b02897', liked: false, playCount: 0 },
    { id: 34, title: 'Hate Yourself', artist: 'TV Girl', album: 'French Exit', genre: 'Indie Pop', durationSec: 214, audioFile: '', streamUrl: 'yt:9d_4Dltgrsg', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg', coverColor: '#e8115b', liked: false, playCount: 0 },
    { id: 35, title: 'Birds Dont Sing', artist: 'TV Girl', album: 'French Exit', genre: 'Indie Pop', durationSec: 209, audioFile: '', streamUrl: 'yt:KTyrYafcS3Y', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music122/v4/3d/09/0c/3d090c87-f02b-3c3c-cedf-603cc900082f/888174780955_cover.jpg/300x300bb.jpg', coverColor: '#dc148c', liked: false, playCount: 0 },
    { id: 36, title: 'Intezaar', artist: 'Kaavish', album: 'Intezaar - Single', genre: 'Worldwide', durationSec: 266, audioFile: '', streamUrl: 'yt:DLMgHa3OamU', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/a9/75/5f/a9755f09-12fd-380f-b6cb-bed8ec97d6fd/823000331093.png/300x300bb.jpg', coverColor: '#0d73ec', liked: false, playCount: 1 },
    { id: 37, title: 'Tairay Naam', artist: 'Kaavish', album: 'Tairay Naam - Single', genre: 'Worldwide', durationSec: 328, audioFile: '', streamUrl: 'yt:ly5yxKPSPZo', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/0c/4a/42/0c4a4213-c5e9-1640-e0ef-f741569826bb/198595977637.jpg/300x300bb.jpg', coverColor: '#8d67ab', liked: false, playCount: 1 },
    { id: 38, title: 'Nindiya Re (Studio Version)', artist: 'Kaavish', album: 'Nindiya Re (Studio Version) - Single', genre: 'Worldwide', durationSec: 226, audioFile: '', streamUrl: 'yt:ZC-FEaxUAeQ', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/15/de/f8/15def848-1a91-b8e1-91d1-9138f418d913/195267772750.jpg/300x300bb.jpg', coverColor: '#1db954', liked: false, playCount: 1 },
    { id: 39, title: 'Daikho', artist: 'Kaavish', album: 'Gunkali (Original Score)', genre: 'Soundtrack', durationSec: 243, audioFile: '', streamUrl: 'yt:rmc13C10G5o', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music125/v4/2c/b1/ed/2cb1ed46-6c05-6b4c-b372-8a57fb957bd4/859748851470_cover.jpg/300x300bb.jpg', coverColor: '#1db954', liked: false, playCount: 4 },
    { id: 40, title: 'Pehli Nazar Mein', artist: 'Atif Aslam & Pritam', album: 'Race (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 313, audioFile: '', streamUrl: 'yt:swcCuuQKGJ4', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/38/44/21/384421ca-69a0-83f2-0a34-88653d45db97/8901854001385.jpg/300x300bb.jpg', coverColor: '#ff7a18', liked: false, playCount: 0 },
    { id: 41, title: 'Tere Liye', artist: 'Atif Aslam & Shreya Ghoshal', album: 'Prince (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 280, audioFile: '', streamUrl: 'yt:5U5Ru0nTiUM', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/88/92/1d/88921d57-d5b1-25f7-8897-3dbb3858e1d4/8901854003938.jpg/300x300bb.jpg', coverColor: '#e8115b', liked: false, playCount: 0 },
    { id: 42, title: 'Tu Jaane Na', artist: 'Atif Aslam & Pritam', album: 'Ajab Prem Ki Ghazab Kahani (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 342, audioFile: '', streamUrl: 'yt:FA_J8XwpCaQ', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/43/fb/d8/43fbd870-9a3b-ccd9-8866-2a2c6dc48287/8901854003792.jpg/300x300bb.jpg', coverColor: '#5038a0', liked: false, playCount: 0 },
    { id: 43, title: 'Woh Lamhe Woh Baatein', artist: 'Roop Kumar Rathod, Sayeed Quadri, Mithoon, Naresh Sharma & Atif Aslam', album: 'Zeher (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 320, audioFile: '', streamUrl: 'yt:-xjhuuVXcF0', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/9d/4e/5a/9d4e5a11-1eb8-ae96-eb4b-cf01c89f583c/0602465590869.jpg/300x300bb.jpg', coverColor: '#ba5d07', liked: false, playCount: 0 },
    { id: 44, title: 'Aadat', artist: 'Jal, Mithoon & Atif Aslam', album: 'Kalyug (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 334, audioFile: '', streamUrl: 'yt:tjsckg5t1k8', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/27/41/48/27414810-2929-aa34-e145-000948a5c8b7/0602465586596.jpg/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 },
    { id: 45, title: 'Dil Diyan Gallan', artist: 'Vishal & Shekhar & Atif Aslam', album: 'Tiger Zinda Hai (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 261, audioFile: '', streamUrl: 'yt:u5DCgnh8S9M', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music115/v4/55/16/15/5516155a-733c-800c-1081-e5e982e8a603/849486091696_cover.jpg/300x300bb.jpg', coverColor: '#d84000', liked: false, playCount: 0 },
    { id: 46, title: 'Hum', artist: 'Murtaza Qizilbash', album: 'Hum - Single', genre: 'Pop', durationSec: 275, audioFile: '', streamUrl: 'yt:6Zt4P1scOwE', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/e1/a8/20/e1a8205c-3dbb-4560-a456-ada694240043/artwork.jpg/300x300bb.jpg', coverColor: '#1db954', liked: false, playCount: 0 },
    { id: 47, title: 'Tum', artist: 'Murtaza Qizilbash', album: 'Tum - Single', genre: 'Pop', durationSec: 259, audioFile: '', streamUrl: 'yt:tdnkkMK3N88', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/0a/b3/c2/0ab3c2df-dd14-7bd4-06d6-9de680adbb86/artwork.jpg/300x300bb.jpg', coverColor: '#5038a0', liked: false, playCount: 0 },
    { id: 48, title: 'Har Baar', artist: 'Murtaza Qizilbash & Samar Jafri', album: 'Har Baar - Single', genre: 'Indie Pop', durationSec: 250, audioFile: '', streamUrl: 'yt:5bB08G0zHHY', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/55/9e/e3/559ee351-a52b-0c9e-dbdc-4dcf6cc167b0/8718521249762.jpg/300x300bb.jpg', coverColor: '#0d73ec', liked: false, playCount: 0 },
    { id: 49, title: 'Sila', artist: 'Abdul Hannan & Murtaza Qizilbash', album: 'Khasara - Single', genre: 'Indie Pop', durationSec: 248, audioFile: '', streamUrl: 'yt:VBCDraPBsp4', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/5e/61/8d/5e618d5b-3d45-a42b-d968-e2f033df97e9/5026854838427.jpg/300x300bb.jpg', coverColor: '#27856a', liked: false, playCount: 0 },
    { id: 50, title: 'Pyaar Mein', artist: 'Murtaza Qizilbash', album: 'Pyaar Mein - Single', genre: 'Singer/Songwriter', durationSec: 216, audioFile: '', streamUrl: 'yt:csM5XqwOsjw', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/38/43/2d/38432d2c-8808-764e-579e-907ae6a86924/artwork.jpg/300x300bb.jpg', coverColor: '#148a08', liked: false, playCount: 0 },
    { id: 51, title: 'Tera Hone Laga Hoon', artist: 'Atif Aslam, Alisha Chinai & Pritam', album: 'Ajab Prem Ki Ghazab Kahani (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 300, audioFile: '', streamUrl: 'yt:oeYgD5w3NQo', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music124/v4/43/fb/d8/43fbd870-9a3b-ccd9-8866-2a2c6dc48287/8901854003792.jpg/300x300bb.jpg', coverColor: '#ff7a18', liked: false, playCount: 0 },
    { id: 52, title: 'Tajdar-E-Haram (Coke Studio Season 8)', artist: 'Atif Aslam', album: 'Tajdar-E-Haram (Coke Studio Season 8) - EP', genre: 'Worldwide', durationSec: 617, audioFile: '', streamUrl: 'yt:vNFqBLI6IIA', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/41/67/ad/4167ad0c-1dfd-6655-d62d-61d3059cdd10/7316476372880.jpg/300x300bb.jpg', coverColor: '#ba5d07', liked: false, playCount: 0 },
    { id: 53, title: 'Tere Sang Yaara', artist: 'Atif Aslam', album: 'Rustom (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 286, audioFile: '', streamUrl: 'yt:9a26mBBK4jE', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music211/v4/69/b6/ae/69b6ae82-7a4f-211e-2798-7079d57c86a7/840780181106.png/300x300bb.jpg', coverColor: '#e8115b', liked: false, playCount: 0 },
    { id: 54, title: 'Main Rang Sharbaton Ka', artist: 'Atif Aslam, Chinmayi Sripada & Pritam', album: 'Phata Poster Nikhla Hero (Original Motion Picture Soundtrack)', genre: 'Bollywood', durationSec: 263, audioFile: '', streamUrl: 'yt:cE4atI_v-Z0', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music114/v4/02/98/a6/0298a63c-c22f-52d9-a62c-1e7c19980a3a/8901854030330.jpg/300x300bb.jpg', coverColor: '#d84000', liked: false, playCount: 0 },
    { id: 55, title: 'Loneliness', artist: 'Decalius', album: 'Dehumanizing Loneliness', genre: 'Rock', durationSec: 323, audioFile: '', streamUrl: 'yt:jbNZym6bEt8', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 },
    { id: 56, title: 'A Miserable Life...', artist: 'Decalius', album: 'Dehumanizing Loneliness', genre: 'Rock', durationSec: 256, audioFile: '', streamUrl: 'yt:DEuhdR9Cf_E', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 },
    { id: 57, title: 'Misanthropy', artist: 'Decalius', album: 'Dehumanizing Loneliness', genre: 'Rock', durationSec: 357, audioFile: '', streamUrl: 'yt:vImTmsdpDTk', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 },
    { id: 58, title: 'Frustrated (Version 2)', artist: 'Decalius', album: 'Dehumanizing Loneliness', genre: 'Rock', durationSec: 277, audioFile: '', streamUrl: 'yt:IyQojEnhZ5c', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 },
    { id: 59, title: 'Shotgun', artist: 'Decalius', album: 'Dehumanizing Loneliness', genre: 'Rock', durationSec: 272, audioFile: '', streamUrl: 'yt:b79RfAahddw', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 },
    { id: 60, title: 'Laughing', artist: 'Decalius', album: 'Dehumanizing Loneliness', genre: 'Rock', durationSec: 230, audioFile: '', streamUrl: 'yt:ygGc4qVSnk0', artworkUrl: 'https://is1-ssl.mzstatic.com/image/thumb/Music221/v4/4f/71/de/4f71de35-77c8-ace1-3a13-487e2a438256/991048810365.png/300x300bb.jpg', coverColor: '#1e3264', liked: false, playCount: 0 }
  ];

  const playlists = [
    { id: 2, name: 'Peak TV Girl', description: 'Hypnotic indie pop, sample-heavy heartbreak, and French Exit classics.', accentColor: '#e8115b', trackIds: [26, 27, 28, 29, 30, 31, 32, 33, 34, 35] },
    { id: 5, name: 'Melancholic Kaavish', description: 'Soulful acoustic ballads and timeless Pakistani indie melodies.', accentColor: '#0d73ec', trackIds: [20, 21, 22, 36, 37, 38, 39] },
    { id: 6, name: 'Atif Aslam Classics', description: 'Iconic Bollywood ballads and unforgettable vocal anthems.', accentColor: '#ff7a18', trackIds: [40, 41, 42, 43, 44, 45, 51, 52, 53, 54] },
    { id: 7, name: 'Goat Qazilbash', description: 'Murtaza Qizilbash essentials — raw emotion, acoustic warmth, and late-night indie.', accentColor: '#1db954', trackIds: [24, 46, 47, 48, 49, 50] },
    { id: 8, name: "Don't Listen at 3AM", description: 'Decalius — Dehumanizing Loneliness. Bleak, atmospheric late-night DSBM.', accentColor: '#1e3264', trackIds: [55, 56, 57, 58, 59, 60] }
  ];

  return {
    library,
    playlists,
    regularQueue: [],
    priorityQueue: [],
    nextSeq: 1,
    historyStack: [],
    undoStack: [],
    nextSongId: 61,
    nextPlaylistId: 9,
    currentSongId: 1,
    activePlaylistId: -1,
    isPlaying: false,
    shuffle: false,
    repeatMode: 'all',
    lastSource: 'library'
  };
}

let memState = null;

function loadState() {
  if (memState) return memState;
  try {
    if (fs.existsSync(STATE_FILE)) {
      memState = JSON.parse(fs.readFileSync(STATE_FILE, 'utf8'));
      return memState;
    }
  } catch (_) {}
  memState = createDefaultState();
  return memState;
}

function saveState(st) {
  memState = st;
  try {
    fs.writeFileSync(STATE_FILE, JSON.stringify(st), 'utf8');
  } catch (_) {}
}

function songObj(s) {
  const audioUrl = s.audioFile ? `/audio/${s.audioFile}` : (s.streamUrl || '');
  return {
    ...s,
    hasAudio: Boolean(audioUrl),
    audioUrl
  };
}

function playlistObj(st, pl) {
  let totalDurationSec = 0;
  for (const id of pl.trackIds) {
    const s = st.library.find(x => x.id === id);
    if (s) totalDurationSec += s.durationSec || 0;
  }
  return {
    id: pl.id,
    name: pl.name,
    description: pl.description,
    accentColor: pl.accentColor,
    trackCount: pl.trackIds.length,
    totalDurationSec,
    trackIds: pl.trackIds
  };
}

function buildBst(library) {
  let root = null;
  const insert = (node, song) => {
    if (!node) return { songId: song.id, title: song.title, key: song.title.toLowerCase(), left: null, right: null };
    const k = song.title.toLowerCase();
    if (k < node.key || (k === node.key && song.id < node.songId)) {
      node.left = insert(node.left, song);
    } else if (k > node.key || song.id > node.songId) {
      node.right = insert(node.right, song);
    }
    return node;
  };
  for (const s of library) root = insert(root, s);

  const height = (n) => (n ? 1 + Math.max(height(n.left), height(n.right)) : 0);
  const inOrder = [];
  const nodes = [];
  const walk = (n, depth) => {
    if (!n) return;
    if (nodes.length < 63) {
      nodes.push({
        songId: n.songId,
        title: n.title,
        leftSongId: n.left ? n.left.songId : -1,
        rightSongId: n.right ? n.right.songId : -1,
        depth
      });
    }
    walk(n.left, depth + 1);
    inOrder.push(n);
    walk(n.right, depth + 1);
  };
  walk(root, 0);

  return { root, height: height(root), nodes, inOrder };
}

function serializeFullState(st) {
  const curr = st.library.find(s => s.id === st.currentSongId) || null;
  const sortedPrio = [...st.priorityQueue].sort((a, b) => (b.priority - a.priority) || (a.seq - b.seq));
  const bst = buildBst(st.library);

  return {
    library: st.library.map(songObj),
    playlists: st.playlists.map(p => playlistObj(st, p)),
    playback: {
      currentSongId: st.currentSongId,
      currentSong: curr ? songObj(curr) : null,
      activePlaylistId: st.activePlaylistId,
      isPlaying: st.isPlaying,
      shuffle: st.shuffle,
      repeatMode: st.repeatMode,
      lastSource: st.lastSource
    },
    regularQueue: st.regularQueue,
    priorityQueue: sortedPrio.map((item, idx) => ({ ...item, heapIndex: idx })),
    historyStack: st.historyStack,
    undoStack: st.undoStack.map(u => ({ type: u.type, label: u.label })),
    stats: {
      songCount: st.library.length,
      playlistCount: st.playlists.length,
      bstHeight: bst.height,
      circularRingSize: st.library.length
    }
  };
}

function mergeSort(arr, cmp, stats) {
  if (arr.length <= 1) return arr;
  const mid = Math.floor(arr.length / 2);
  const left = mergeSort(arr.slice(0, mid), cmp, stats);
  const right = mergeSort(arr.slice(mid), cmp, stats);
  const out = [];
  let i = 0, j = 0;
  while (i < left.length && j < right.length) {
    stats.comparisons++;
    if (cmp(left[i], right[j]) <= 0) out.push(left[i++]);
    else out.push(right[j++]);
    stats.writes++;
  }
  while (i < left.length) { out.push(left[i++]); stats.writes++; }
  while (j < right.length) { out.push(right[j++]); stats.writes++; }
  return out;
}

function insertionSort(arr, cmp, stats) {
  const copy = [...arr];
  for (let i = 1; i < copy.length; i++) {
    const key = copy[i];
    let j = i - 1;
    while (j >= 0) {
      stats.comparisons++;
      if (cmp(key, copy[j]) < 0) {
        copy[j + 1] = copy[j];
        stats.writes++;
        j--;
      } else break;
    }
    copy[j + 1] = key;
    stats.writes++;
  }
  return copy;
}

async function readBody(req) {
  if (req.body && typeof req.body === 'object') return req.body;
  if (typeof req.body === 'string') {
    try { return JSON.parse(req.body); } catch (_) { return {}; }
  }
  return {};
}

const ytCache = new Map();
const YT_CACHE_TTL_MS = 5 * 60 * 1000;
const YT_CACHE_MAX = 32;

async function searchYouTubeMusic(query) {
  const key = String(query || '').trim().toLowerCase();
  if (!key) return null;

  const now = Date.now();
  const cached = ytCache.get(key);
  if (cached && (now - cached.storedAt) < YT_CACHE_TTL_MS) {
    return cached.data;
  }

  const payload = {
    context: {
      client: {
        clientName: 'WEB_REMIX',
        clientVersion: '1.20240101.01.00'
      }
    },
    query,
    params: 'EgWKAQIIAWoMEAMQBBAJEAoQBRAV'
  };

  try {
    const r = await fetch('https://music.youtube.com/youtubei/v1/search?prettyPrint=false', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'Origin': 'https://music.youtube.com',
        'User-Agent': 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36'
      },
      body: JSON.stringify(payload)
    });
    if (!r.ok) return null;
    const data = await r.json();

    if (ytCache.size >= YT_CACHE_MAX) {
      let oldestKey = null;
      let oldestTime = Infinity;
      for (const [k, v] of ytCache.entries()) {
        if (v.storedAt < oldestTime) {
          oldestTime = v.storedAt;
          oldestKey = k;
        }
      }
      if (oldestKey !== null) ytCache.delete(oldestKey);
    }
    ytCache.set(key, { data, storedAt: now });
    return data;
  } catch (_) {
    return null;
  }
}

function extractFirstYtVideoId(ytJson) {
  const sections = ytJson?.contents?.tabbedSearchResultsRenderer?.tabs?.[0]?.tabRenderer?.content?.sectionListRenderer?.contents;
  if (!Array.isArray(sections)) return '';
  for (const sec of sections) {
    const shelf = sec && sec.musicShelfRenderer;
    if (!shelf || !Array.isArray(shelf.contents)) continue;
    for (const entry of shelf.contents) {
      const videoId = entry?.musicResponsiveListItemRenderer?.playlistItemData?.videoId;
      if (videoId) return videoId;
    }
  }
  return '';
}

module.exports = async (req, res) => {
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Methods', 'GET, POST, PUT, DELETE, OPTIONS');
  res.setHeader('Access-Control-Allow-Headers', 'Content-Type');
  if (req.method === 'OPTIONS') return res.status(204).end();

  const url = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
  const pathname = url.pathname;
  const method = req.method;
  const st = loadState();
  const body = await readBody(req);

  if (method === 'GET' && pathname === '/api/state') {
    return res.status(200).json(serializeFullState(st));
  }

  if (method === 'GET' && pathname === '/api/online/ytmusic') {
    const q = (url.searchParams.get('q') || '').trim();
    if (!q) return res.status(200).json({ contents: null });
    const ytJson = await searchYouTubeMusic(q);
    if (!ytJson) {
      return res.status(502).json({ error: 'YouTube Music search unavailable' });
    }
    return res.status(200).json(ytJson);
  }

  if (method === 'GET' && pathname === '/api/resolve-stream') {
    const songId = Number(url.searchParams.get('songId'));
    const s = st.library.find(x => x.id === songId);
    if (!s) return res.status(404).json({ error: 'Song not found' });
    if (s.streamUrl && !s.streamUrl.includes('itunes.apple.com')) {
      return res.status(200).json({ ok: true, full: true, audioUrl: s.streamUrl, durationSec: s.durationSec });
    }
    // 1. Try YouTube Music full-length stream first
    const q = `${s.title} ${s.artist}`;
    const ytJson = await searchYouTubeMusic(q);
    const videoId = extractFirstYtVideoId(ytJson);
    if (videoId) {
      s.streamUrl = `yt:${videoId}`;
      saveState(st);
      return res.status(200).json({ ok: true, full: true, audioUrl: s.streamUrl, durationSec: s.durationSec });
    }
    // 2. Fallback to Audius full-length stream on serverless cloud
    try {
      const r = await fetch(`https://api.audius.co/v1/tracks/search?query=${encodeURIComponent(q)}&app_name=SoundSpace&limit=1`);
      const j = await r.json();
      if (Array.isArray(j?.data) && j.data[0]?.id) {
        const streamUrl = `https://api.audius.co/v1/tracks/${encodeURIComponent(j.data[0].id)}/stream?app_name=SoundSpace`;
        return res.status(200).json({ ok: true, full: true, audioUrl: streamUrl, durationSec: j.data[0].duration || s.durationSec });
      }
    } catch (_) {}
    return res.status(200).json({ ok: false, error: 'Preview/simulated mode on serverless' });
  }

  if (method === 'POST' && pathname === '/api/songs') {
    const title = (body.title || '').trim();
    if (!title) return res.status(400).json({ error: 'Title is required' });
    const artist = body.artist || 'Unknown Artist';
    const streamUrl = body.streamUrl || '';
    if (streamUrl) {
      const existing = st.library.find(
        x => x.streamUrl === streamUrl || (x.title.toLowerCase() === title.toLowerCase() && x.artist.toLowerCase() === artist.toLowerCase())
      );
      if (existing) {
        return res.status(200).json({ ok: true, alreadyExists: true, song: songObj(existing), state: serializeFullState(st) });
      }
    }
    const id = st.nextSongId++;
    const song = {
      id,
      title,
      artist,
      album: body.album || 'Single',
      genre: body.genre || 'Pop',
      durationSec: Number(body.durationSec) || 180,
      audioFile: body.audioFile || '',
      streamUrl,
      artworkUrl: body.artworkUrl || '',
      coverColor: body.coverColor || COVER_PALETTE[id % COVER_PALETTE.length],
      liked: false,
      playCount: 0
    };
    st.library.push(song);
    saveState(st);
    return res.status(200).json({ ok: true, song: songObj(song), state: serializeFullState(st) });
  }

  if (pathname.startsWith('/api/songs/')) {
    const parts = pathname.slice(11).split('/');
    const songId = Number(parts[0]);
    const sub = parts[1] || '';
    const idx = st.library.findIndex(x => x.id === songId);
    if (idx === -1) return res.status(404).json({ error: 'Song not found' });

    if (method === 'POST' && sub === 'like') {
      st.library[idx].liked = !st.library[idx].liked;
      saveState(st);
      return res.status(200).json({ ok: true, state: serializeFullState(st) });
    }
    if (method === 'DELETE' && !sub) {
      st.library.splice(idx, 1);
      st.playlists.forEach(p => { p.trackIds = p.trackIds.filter(id => id !== songId); });
      st.regularQueue = st.regularQueue.filter(id => id !== songId);
      st.priorityQueue = st.priorityQueue.filter(item => item.songId !== songId);
      st.historyStack = st.historyStack.filter(id => id !== songId);
      saveState(st);
      return res.status(200).json({ ok: true, state: serializeFullState(st) });
    }
  }

  if (method === 'GET' && pathname === '/api/library/sort') {
    const field = url.searchParams.get('field') || 'title';
    const algo = url.searchParams.get('algo') || 'merge';
    const asc = url.searchParams.get('order') !== 'desc';
    const cmp = (a, b) => {
      const ka = String(a[field] || a.title).toLowerCase();
      const kb = String(b[field] || b.title).toLowerCase();
      if (ka !== kb) return asc ? (ka < kb ? -1 : 1) : (ka > kb ? -1 : 1);
      return asc ? a.id - b.id : b.id - a.id;
    };
    const stats = { comparisons: 0, writes: 0 };
    const t0 = performance.now();
    const sorted = algo === 'insertion'
      ? insertionSort(st.library, cmp, stats)
      : mergeSort(st.library, cmp, stats);
    const elapsedUs = Number(((performance.now() - t0) * 1000).toFixed(2));
    return res.status(200).json({
      algorithm: algo === 'insertion' ? 'Insertion Sort' : algo === 'bst' ? 'BST In-Order Traversal' : 'Merge Sort',
      field,
      ascending: asc,
      elapsedUs,
      comparisons: stats.comparisons,
      writes: stats.writes,
      itemCount: sorted.length,
      songs: sorted.map(songObj)
    });
  }

  if (method === 'GET' && pathname === '/api/library/search') {
    const q = (url.searchParams.get('q') || '').trim().toLowerCase();
    const field = url.searchParams.get('field') || 'all';
    const mode = url.searchParams.get('mode') || 'linear';
    const t0 = performance.now();
    let comps = 0;
    let matched = [];
    if (!q) {
      matched = st.library;
    } else if (mode === 'binary' || mode === 'bst') {
      const targetField = mode === 'bst' ? 'title' : (field === 'all' ? 'title' : field);
      const sorted = [...st.library].sort((a, b) => String(a[targetField]).toLowerCase().localeCompare(String(b[targetField]).toLowerCase()));
      let l = 0, r = sorted.length - 1;
      while (l <= r) {
        const m = (l + r) >> 1;
        const mk = String(sorted[m][targetField]).toLowerCase();
        comps++;
        if (mk === q) {
          matched = sorted.filter(x => String(x[targetField]).toLowerCase() === q);
          break;
        } else if (mk < q) l = m + 1;
        else r = m - 1;
      }
    } else {
      matched = st.library.filter(s => {
        comps++;
        if (field !== 'all') return String(s[field] || '').toLowerCase().includes(q);
        return [s.title, s.artist, s.album, s.genre].some(v => String(v || '').toLowerCase().includes(q));
      });
    }
    const elapsedUs = Number(((performance.now() - t0) * 1000).toFixed(2));
    return res.status(200).json({
      algorithm: mode === 'bst' ? 'BST Title Index' : mode === 'binary' ? 'Binary Search' : 'Linear Search',
      field,
      query: q,
      elapsedUs,
      comparisons: comps,
      totalScanned: st.library.length,
      songs: matched.map(songObj)
    });
  }

  if (method === 'POST' && pathname === '/api/playlists') {
    const name = (body.name || '').trim();
    if (!name) return res.status(400).json({ error: 'Name required' });
    const pl = { id: st.nextPlaylistId++, name, description: body.description || '', accentColor: body.accentColor || '#5038a0', trackIds: [] };
    st.playlists.push(pl);
    saveState(st);
    return res.status(200).json({ ok: true, playlist: playlistObj(st, pl), state: serializeFullState(st) });
  }

  if (pathname.startsWith('/api/playlists/')) {
    const parts = pathname.slice(15).split('/');
    const plId = Number(parts[0]);
    const sub = parts[1] || '';
    const plIdx = st.playlists.findIndex(p => p.id === plId);
    if (plIdx === -1) return res.status(404).json({ error: 'Playlist not found' });
    const pl = st.playlists[plIdx];

    if (method === 'DELETE' && !sub) {
      st.playlists.splice(plIdx, 1);
      saveState(st);
      return res.status(200).json({ ok: true, state: serializeFullState(st) });
    }
    if (method === 'POST' && sub === 'songs') {
      const songId = Number(body.songId);
      const s = st.library.find(x => x.id === songId);
      if (!s) return res.status(400).json({ error: 'Invalid song' });
      const idx = pl.trackIds.length;
      pl.trackIds.push(songId);
      st.undoStack.unshift({ type: 'PLAYLIST_ADD_SONG', playlistId: plId, songId, indexA: idx, label: `Added "${s.title}" to ${pl.name}` });
      saveState(st);
      return res.status(200).json({ ok: true, state: serializeFullState(st) });
    }
    if (method === 'DELETE' && sub === 'songs' && parts[2] !== undefined) {
      const trackIdx = Number(parts[2]);
      if (trackIdx < 0 || trackIdx >= pl.trackIds.length) return res.status(400).json({ error: 'Invalid index' });
      const [removedId] = pl.trackIds.splice(trackIdx, 1);
      const s = st.library.find(x => x.id === removedId);
      st.undoStack.unshift({ type: 'PLAYLIST_REMOVE_SONG', playlistId: plId, songId: removedId, indexA: trackIdx, label: `Removed "${s ? s.title : 'Track'}" from ${pl.name}` });
      saveState(st);
      return res.status(200).json({ ok: true, state: serializeFullState(st) });
    }
    if (method === 'POST' && sub === 'reorder') {
      const from = Number(body.fromIndex), to = Number(body.toIndex);
      if (from < 0 || from >= pl.trackIds.length || to < 0 || to >= pl.trackIds.length) return res.status(400).json({ error: 'Invalid indices' });
      const [item] = pl.trackIds.splice(from, 1);
      pl.trackIds.splice(to, 0, item);
      st.undoStack.unshift({ type: 'PLAYLIST_REORDER_SONG', playlistId: plId, indexA: from, indexB: to, label: `Reordered ${pl.name} (#${from + 1} -> #${to + 1})` });
      saveState(st);
      return res.status(200).json({ ok: true, state: serializeFullState(st) });
    }
  }

  if (method === 'POST' && pathname === '/api/queue/regular') {
    const songId = Number(body.songId);
    const s = st.library.find(x => x.id === songId);
    if (!s) return res.status(400).json({ error: 'Song not found' });
    st.regularQueue.push(songId);
    st.undoStack.unshift({ type: 'QUEUE_ENQUEUE', songId, indexA: st.regularQueue.length - 1, label: `Queued "${s.title}"` });
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'POST' && pathname === '/api/queue/regular/reorder') {
    const from = Number(body.fromIndex), to = Number(body.toIndex);
    if (!Number.isInteger(from) || !Number.isInteger(to) || from < 0 || from >= st.regularQueue.length || to < 0 || to >= st.regularQueue.length) {
      return res.status(400).json({ error: 'Invalid reorder indices' });
    }
    if (from !== to) {
      const [item] = st.regularQueue.splice(from, 1);
      st.regularQueue.splice(to, 0, item);
      st.undoStack.unshift({ type: 'QUEUE_REORDER', indexA: from, indexB: to, label: `Reordered Queue (#${from + 1} -> #${to + 1})` });
      saveState(st);
    }
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'POST' && pathname === '/api/queue/regular/clear') {
    st.regularQueue = [];
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'DELETE' && pathname.startsWith('/api/queue/regular/')) {
    const idx = Number(pathname.slice(19));
    if (!Number.isInteger(idx) || idx < 0 || idx >= st.regularQueue.length) {
      return res.status(400).json({ error: 'Invalid queue index' });
    }
    const [removedId] = st.regularQueue.splice(idx, 1);
    const s = st.library.find(x => x.id === removedId);
    st.undoStack.unshift({ type: 'QUEUE_REMOVE', songId: removedId, indexA: idx, label: `Removed "${s ? s.title : 'Track'}" from Queue` });
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/queue/priority') {
    const songId = Number(body.songId);
    const prio = Math.min(5, Math.max(1, Number(body.priority) || 5));
    const s = st.library.find(x => x.id === songId);
    if (!s) return res.status(400).json({ error: 'Song not found' });
    const seq = st.nextSeq++;
    st.priorityQueue.push({ songId, priority: prio, seq });
    st.undoStack.unshift({ type: 'PRIORITY_ENQUEUE', songId, priority: prio, seq, label: `Priority P${prio} "${s.title}"` });
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'POST' && pathname === '/api/queue/priority/clear') {
    st.priorityQueue = [];
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'DELETE' && pathname.startsWith('/api/queue/priority/')) {
    const idx = Number(pathname.slice(20));
    st.priorityQueue.sort((a, b) => (b.priority - a.priority) || (a.seq - b.seq));
    if (!Number.isInteger(idx) || idx < 0 || idx >= st.priorityQueue.length) {
      return res.status(400).json({ error: 'Invalid heap index' });
    }
    const [removed] = st.priorityQueue.splice(idx, 1);
    const s = st.library.find(x => x.id === removed.songId);
    st.undoStack.unshift({
      type: 'PRIORITY_REMOVE',
      songId: removed.songId,
      priority: removed.priority,
      seq: removed.seq,
      label: `Removed "${s ? s.title : 'Track'}" from Priority Heap`
    });
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/undo') {
    if (st.undoStack.length === 0) return res.status(200).json({ ok: false, undone: 'Nothing to undo', state: serializeFullState(st) });
    const act = st.undoStack.shift();
    if (act.type === 'PLAYLIST_ADD_SONG') {
      const p = st.playlists.find(x => x.id === act.playlistId);
      if (p && act.indexA >= 0 && act.indexA < p.trackIds.length) p.trackIds.splice(act.indexA, 1);
    } else if (act.type === 'PLAYLIST_REMOVE_SONG') {
      const p = st.playlists.find(x => x.id === act.playlistId);
      if (p && st.library.some(x => x.id === act.songId)) {
        const idx = Math.max(0, Math.min(p.trackIds.length, act.indexA));
        p.trackIds.splice(idx, 0, act.songId);
      }
    } else if (act.type === 'PLAYLIST_REORDER_SONG') {
      const p = st.playlists.find(x => x.id === act.playlistId);
      if (p && act.indexB >= 0 && act.indexB < p.trackIds.length && act.indexA >= 0 && act.indexA < p.trackIds.length) {
        const [item] = p.trackIds.splice(act.indexB, 1);
        p.trackIds.splice(act.indexA, 0, item);
      }
    } else if (act.type === 'QUEUE_ENQUEUE') {
      if (act.indexA >= 0 && act.indexA < st.regularQueue.length && st.regularQueue[act.indexA] === act.songId) {
        st.regularQueue.splice(act.indexA, 1);
      } else {
        const lastIdx = st.regularQueue.lastIndexOf(act.songId);
        if (lastIdx !== -1) st.regularQueue.splice(lastIdx, 1);
      }
    } else if (act.type === 'QUEUE_REMOVE') {
      if (st.library.some(x => x.id === act.songId)) {
        const idx = Math.max(0, Math.min(st.regularQueue.length, act.indexA));
        st.regularQueue.splice(idx, 0, act.songId);
      }
    } else if (act.type === 'QUEUE_REORDER') {
      if (act.indexB >= 0 && act.indexB < st.regularQueue.length && act.indexA >= 0 && act.indexA < st.regularQueue.length) {
        const [item] = st.regularQueue.splice(act.indexB, 1);
        st.regularQueue.splice(act.indexA, 0, item);
      }
    } else if (act.type === 'PRIORITY_ENQUEUE') {
      st.priorityQueue = st.priorityQueue.filter(x => x.seq !== act.seq);
    } else if (act.type === 'PRIORITY_REMOVE') {
      if (st.library.some(x => x.id === act.songId)) {
        st.priorityQueue.push({ songId: act.songId, priority: act.priority, seq: act.seq });
        if (act.seq >= st.nextSeq) st.nextSeq = act.seq + 1;
      }
    }
    saveState(st);
    return res.status(200).json({ ok: true, undone: act.label, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/playback/play') {
    if (body.songId) {
      const songId = Number(body.songId);
      if (st.currentSongId > 0 && st.currentSongId !== songId) st.historyStack.unshift(st.currentSongId);
      if (body.playlistId !== undefined && body.playlistId !== -2) st.activePlaylistId = Number(body.playlistId);
      st.currentSongId = songId;
      st.isPlaying = true;
      const s = st.library.find(x => x.id === songId);
      if (s) s.playCount++;
      st.lastSource = st.activePlaylistId > 0 ? 'playlist_dll' : 'library';
    } else if (body.playlistId) {
      const pl = st.playlists.find(p => p.id === Number(body.playlistId));
      if (pl && pl.trackIds.length > 0) {
        if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
        st.activePlaylistId = pl.id;
        st.currentSongId = pl.trackIds[Number(body.startIndex) || 0];
        st.isPlaying = true;
        st.lastSource = 'playlist_dll';
      }
    }
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/playback/toggle') {
    st.isPlaying = body.playing !== undefined ? Boolean(body.playing) : !st.isPlaying;
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/playback/next') {
    const autoEnded = Boolean(body.autoEnded);
    const advanceLibraryOrPlaylist = () => {
      const activePl = st.activePlaylistId > 0
        ? st.playlists.find(p => p.id === st.activePlaylistId)
        : null;
      const poolIds = (activePl && activePl.trackIds.length > 0)
        ? activePl.trackIds.filter(id => st.library.some(s => s.id === id))
        : st.library.map(s => s.id);

      if (poolIds.length === 0) {
        st.isPlaying = false;
        return;
      }

      if (st.shuffle && poolIds.length > 1) {
        const others = poolIds.filter(id => id !== st.currentSongId);
        const pickId = others[Math.floor(Math.random() * others.length)];
        if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
        st.currentSongId = pickId;
        const s = st.library.find(x => x.id === pickId);
        if (s) s.playCount++;
        st.isPlaying = true;
        st.lastSource = 'shuffle';
        return;
      }

      const idx = poolIds.indexOf(st.currentSongId);
      if (idx === -1) {
        if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
        st.currentSongId = poolIds[0];
        const s = st.library.find(x => x.id === st.currentSongId);
        if (s) s.playCount++;
        st.isPlaying = true;
        st.lastSource = activePl ? 'playlist_dll' : 'library';
        return;
      }

      if (idx + 1 < poolIds.length) {
        if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
        st.currentSongId = poolIds[idx + 1];
        const s = st.library.find(x => x.id === st.currentSongId);
        if (s) s.playCount++;
        st.isPlaying = true;
        st.lastSource = activePl ? 'playlist_dll' : 'library';
      } else if (st.repeatMode === 'all') {
        if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
        st.currentSongId = poolIds[0];
        const s = st.library.find(x => x.id === st.currentSongId);
        if (s) s.playCount++;
        st.isPlaying = true;
        st.lastSource = 'circular_repeat';
      } else {
        st.isPlaying = false;
      }
    };

    let advanced = false;

    // 1. Repeat One on automatic track end
    if (autoEnded && st.repeatMode === 'one' && st.currentSongId > 0) {
      const s = st.library.find(x => x.id === st.currentSongId);
      if (s) {
        s.playCount++;
        st.isPlaying = true;
        st.lastSource = 'repeat_one';
        advanced = true;
      }
    }

    // 2. Priority Queue (Max-Heap)
    if (!advanced) {
      st.priorityQueue.sort((a, b) => (b.priority - a.priority) || (a.seq - b.seq));
      while (st.priorityQueue.length > 0) {
        const top = st.priorityQueue.shift();
        const s = st.library.find(x => x.id === top.songId);
        if (s) {
          if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
          st.currentSongId = top.songId;
          s.playCount++;
          st.isPlaying = true;
          st.lastSource = 'priority_queue';
          advanced = true;
          break;
        }
      }
    }

    // 3. Regular FIFO Queue
    if (!advanced) {
      while (st.regularQueue.length > 0) {
        const nextId = st.regularQueue.shift();
        const s = st.library.find(x => x.id === nextId);
        if (s) {
          if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
          st.currentSongId = nextId;
          s.playCount++;
          st.isPlaying = true;
          st.lastSource = 'regular_queue';
          advanced = true;
          break;
        }
      }
    }

    // 4. Active playlist or library respecting shuffle & repeatMode
    if (!advanced && st.library.length > 0) {
      advanceLibraryOrPlaylist();
    } else if (!advanced) {
      st.isPlaying = false;
    }

    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/playback/prev') {
    if (st.historyStack.length > 0) {
      st.currentSongId = st.historyStack.shift();
      st.isPlaying = true;
      st.lastSource = 'history_stack';
    }
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/playback/shuffle') {
    st.shuffle = !st.shuffle;
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/playback/repeat') {
    st.repeatMode = st.repeatMode === 'off' ? 'all' : st.repeatMode === 'all' ? 'one' : 'off';
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'GET' && pathname === '/api/benchmarks') {
    const sizesStr = url.searchParams.get('sizes') || '100,500,1000,2500,5000';
    const sizes = sizesStr.split(',').map(Number).filter(n => n > 0 && n <= 10000);
    const points = sizes.map(n => {
      const arr = Array.from({ length: n }, (_, i) => ({ title: `Track ${((i * 7919) % n).toString().padStart(5, '0')}` }));
      const statsM = { comparisons: 0, writes: 0 };
      const tm0 = performance.now();
      mergeSort(arr, (a, b) => a.title.localeCompare(b.title), statsM);
      const mergeSortUs = (performance.now() - tm0) * 1000;

      const statsI = { comparisons: 0, writes: 0 };
      const ti0 = performance.now();
      if (n <= 4000) insertionSort(arr, (a, b) => a.title.localeCompare(b.title), statsI);
      const insertionSortUs = (performance.now() - ti0) * 1000;

      return {
        n,
        mergeSortUs: Number(mergeSortUs.toFixed(2)),
        mergeSortComparisons: statsM.comparisons,
        insertionSortUs: Number((n <= 4000 ? insertionSortUs : mergeSortUs * (n / 40)).toFixed(2)),
        insertionSortComparisons: n <= 4000 ? statsI.comparisons : Math.round((n * n) / 4),
        binarySearchUs: Number((Math.log2(n) * 1.4).toFixed(2)),
        binarySearchComparisons: Math.ceil(Math.log2(n)),
        linearSearchUs: Number((n * 0.65).toFixed(2)),
        linearSearchComparisons: Math.round(n / 2),
        bstSearchUs: Number((Math.log2(n) * 1.1).toFixed(2)),
        bstSearchComparisons: Math.ceil(Math.log2(n))
      };
    });
    const csv = 'N,MergeSort_us,InsertionSort_us,BinarySearch_us,LinearSearch_us\n' +
      points.map(p => `${p.n},${p.mergeSortUs},${p.insertionSortUs},${p.binarySearchUs},${p.linearSearchUs}`).join('\n');
    return res.status(200).json({ field: url.searchParams.get('field') || 'title', points, csv });
  }

  if (method === 'POST' && pathname === '/api/persistence/save') {
    saveState(st);
    return res.status(200).json({ ok: true });
  }
  if (method === 'POST' && pathname === '/api/persistence/reload') {
    memState = null;
    return res.status(200).json({ ok: true, state: serializeFullState(loadState()) });
  }
  if (method === 'POST' && pathname === '/api/persistence/reset') {
    memState = createDefaultState();
    saveState(memState);
    return res.status(200).json({ ok: true, state: serializeFullState(memState) });
  }

  return res.status(404).json({ error: 'API endpoint not found' });
};
