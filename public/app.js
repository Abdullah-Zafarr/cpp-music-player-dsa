/* ==========================================================================
   SoundSpace – Spotify Premium Frontend powered by C++14 Manual DSA Engine
   ========================================================================== */

(() => {
  'use strict';

  const state = {
    data: null,
    view: 'home',            // home | library | liked | playlist | search | dsa | benchmarks
    activePlaylistViewId: null,
    homeFilter: 'all',       // all | music | playlists | audio
    sidebarFilter: 'all',    // all | playlists | dsa
    rightTab: 'now-playing', // now-playing | queue | history
    rightOpen: true,

    // Navigation history for Spotify < > buttons
    navHistory: [{ view: 'home', playlistId: null }],
    navIndex: 0,

    // Sorting & Searching state
    sortField: 'title',
    sortAlgo: 'merge',
    sortOrder: 'asc',
    sortedSongs: null,
    lastSortStats: null,

    searchQuery: '',
    searchMode: 'linear',    // linear | binary | bst
    searchField: 'all',      // all | title | artist | album | genre
    searchResults: null,
    lastSearchStats: null,

    // DSA & Benchmarks cache
    dsaInspect: null,
    benchData: null,
    benchRunning: false,

    // Online Catalog (iTunes Search + Audius Public API - zero API keys needed)
    onlineFeed: { trending: [], recommended: [], loading: false, loaded: false },
    onlineSearch: { query: '', filter: 'all', results: [], loading: false },

    // Playback runtime (Real Audio + Simulated Fallback)
    loadedSongId: null,
    loadedAudioUrl: '',
    simElapsed: 0,
    simTimer: null,
    isSeeking: false,
    volume: 0.8,
    muted: false
  };

  const audioEl = document.getElementById('audio-element');

  // ==================== UTILITIES ====================
  function esc(str) {
    if (str === null || str === undefined) return '';
    return String(str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#39;');
  }

  function formatTime(sec) {
    const s = Math.max(0, Math.floor(Number(sec) || 0));
    const m = Math.floor(s / 60);
    const rem = s % 60;
    return `${m}:${rem < 10 ? '0' : ''}${rem}`;
  }

  function formatDurationLong(sec) {
    const total = Math.max(0, Math.floor(Number(sec) || 0));
    const hrs = Math.floor(total / 3600);
    const mins = Math.floor((total % 3600) / 60);
    const s = total % 60;
    if (hrs > 0) return `${hrs} hr ${mins} min`;
    return `${mins} min ${s} sec`;
  }

  function songById(id) {
    if (!state.data || !state.data.library) return null;
    return state.data.library.find(s => s.id === id) || null;
  }

  function playlistById(id) {
    if (!state.data || !state.data.playlists) return null;
    return state.data.playlists.find(p => p.id === id) || null;
  }

  function showToast(msg, green = false) {
    const wrap = document.getElementById('toast-container');
    const el = document.createElement('div');
    el.className = 'toast' + (green ? ' green' : '');
    el.textContent = msg;
    wrap.appendChild(el);
    setTimeout(() => {
      el.style.opacity = '0';
      el.style.transition = 'opacity 0.25s';
      setTimeout(() => el.remove(), 260);
    }, 2600);
  }

  async function api(url, opts = {}) {
    const res = await fetch(url, opts);
    if (!res.ok) {
      const txt = await res.text();
      throw new Error(txt || `HTTP ${res.status}`);
    }
    const ct = res.headers.get('content-type') || '';
    if (ct.includes('application/json')) return res.json();
    return res.text();
  }

  async function apiPost(url, bodyObj = {}) {
    return api(url, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(bodyObj)
    });
  }

  function sourceLabel(src) {
    switch (src) {
      case 'priority_queue': return 'Priority Max-Heap';
      case 'regular_queue': return 'Regular FIFO Queue';
      case 'circular_repeat': return 'Circular LL Repeat-All';
      case 'history_stack': return 'Playback History Stack';
      case 'playlist_dll': return 'Playlist Doubly LL';
      case 'repeat_one': return 'Repeat One';
      case 'shuffle': return 'Fisher-Yates Shuffle';
      default: return 'Local Library';
    }
  }

  // Generate crisp Spotify-style album cover (real artwork URL if available, else SVG gradient)
  function coverSvg(color, title, size = '100%', artworkUrl = '') {
    if (artworkUrl) {
      return `<img src="${esc(artworkUrl)}" alt="${esc(title)}" class="cover-img" loading="lazy" />`;
    }
    const c = color || '#1db954';
    const initials = (title || 'SS')
      .split(/\s+/)
      .slice(0, 2)
      .map(w => w[0] || '')
      .join('')
      .toUpperCase();
    return `
      <svg viewBox="0 0 120 120" width="${size}" height="${size}" style="display:block;width:100%;height:100%">
        <defs>
          <linearGradient id="g_${esc(c.replace('#',''))}" x1="0" y1="0" x2="1" y2="1">
            <stop offset="0%" stop-color="${esc(c)}" />
            <stop offset="100%" stop-color="#111111" />
          </linearGradient>
        </defs>
        <rect width="120" height="120" fill="url(#g_${esc(c.replace('#',''))})" />
        <circle cx="96" cy="24" r="36" fill="rgba(255,255,255,0.09)" />
        <circle cx="20" cy="108" r="42" fill="rgba(0,0,0,0.22)" />
        <text x="60" y="70" text-anchor="middle" fill="rgba(255,255,255,0.92)" font-family="Plus Jakarta Sans, sans-serif" font-weight="800" font-size="36">${esc(initials)}</text>
      </svg>
    `;
  }

  function playlistMosaicHtml(pl) {
    const colors = [];
    for (const id of pl.trackIds || []) {
      const s = songById(id);
      if (s) colors.push(s.coverColor);
      if (colors.length >= 4) break;
    }
    if (colors.length === 0) {
      return coverSvg(pl.accentColor, pl.name);
    }
    while (colors.length < 4) colors.push(pl.accentColor || '#5038a0');
    return `
      <div class="mosaic-2x2">
        ${colors.map((c, idx) => `<div class="mosaic-cell" style="background:linear-gradient(135deg, ${esc(c)}, #121212 ${80 + idx * 5}%)"></div>`).join('')}
      </div>
    `;
  }

  const PLAY_SVG = `<svg viewBox="0 0 16 16" width="16" height="16"><path fill="currentColor" d="M3 1.713a.7.7 0 0 1 1.05-.607l10.89 6.288a.7.7 0 0 1 0 1.212L4.05 14.894A.7.7 0 0 1 3 14.288V1.713z"/></svg>`;
  const PAUSE_SVG = `<svg viewBox="0 0 16 16" width="16" height="16"><path fill="currentColor" d="M2.7 1a.7.7 0 0 0-.7.7v12.6a.7.7 0 0 0 .7.7h2.6a.7.7 0 0 0 .7-.7V1.7a.7.7 0 0 0-.7-.7H2.7zm8 0a.7.7 0 0 0-.7.7v12.6a.7.7 0 0 0 .7.7h2.6a.7.7 0 0 0 .7-.7V1.7a.7.7 0 0 0-.7-.7h-2.6z"/></svg>`;
  const CHECK_FILLED_SVG = `<svg viewBox="0 0 16 16" width="16" height="16"><path fill="currentColor" d="M0 8a8 8 0 1 1 16 0A8 8 0 0 1 0 8zm11.748-1.97a.75.75 0 0 0-1.06-1.06l-4.47 4.47-1.405-1.406a.75.75 0 1 0-1.061 1.06l2.466 2.467 5.53-5.53z"/></svg>`;
  const PLUS_CIRCLE_SVG = `<svg viewBox="0 0 16 16" width="16" height="16"><path fill="currentColor" d="M8 1.5a6.5 6.5 0 1 0 0 13 6.5 6.5 0 0 0 0-13zM0 8a8 8 0 1 1 16 0A8 8 0 0 1 0 8z"/><path fill="currentColor" d="M11.75 8a.75.75 0 0 1-.75.75H8.75V11a.75.75 0 0 1-1.5 0V8.75H5a.75.75 0 0 1 0-1.5h2.25V5a.75.75 0 0 1 1.5 0v2.25H11a.75.75 0 0 1 .75.75z"/></svg>`;

  // ==================== HYBRID PLAYBACK (REAL AUDIO + SIMULATED FALLBACK) ====================
  function stopSimTimer() {
    if (state.simTimer) {
      clearInterval(state.simTimer);
      state.simTimer = null;
    }
  }

  function updateProgressUI(currentSec, totalSec) {
    const dur = Math.max(1, Number(totalSec) || 1);
    const cur = Math.min(dur, Math.max(0, Number(currentSec) || 0));
    const pct = (cur / dur) * 100;
    document.getElementById('time-current').textContent = formatTime(cur);
    document.getElementById('time-total').textContent = formatTime(dur);
    if (!state.isSeeking) {
      document.getElementById('progress-fill').style.width = `${pct}%`;
      document.getElementById('progress-slider').value = pct;
    }
  }

  function syncAudioPlayback() {
    const pb = state.data && state.data.playback;
    const song = pb ? pb.currentSong : null;

    if (!song) {
      stopSimTimer();
      audioEl.pause();
      state.loadedSongId = null;
      state.loadedAudioUrl = '';
      state.simElapsed = 0;
      updateProgressUI(0, 0);
      return;
    }

    const trackChanged = state.loadedSongId !== song.id || state.loadedAudioUrl !== (song.audioUrl || '');
    if (trackChanged) {
      state.loadedSongId = song.id;
      state.loadedAudioUrl = song.audioUrl || '';
      state.simElapsed = 0;
      stopSimTimer();

      if (song.hasAudio && song.audioUrl) {
        audioEl.src = song.audioUrl;
        audioEl.currentTime = 0;
        audioEl.volume = state.muted ? 0 : state.volume;
      } else {
        audioEl.pause();
        audioEl.removeAttribute('src');
        audioEl.load();
      }
      updateProgressUI(0, song.durationSec);
    }

    if (song.hasAudio && song.audioUrl) {
      stopSimTimer();
      audioEl.volume = state.muted ? 0 : state.volume;
      if (pb.isPlaying) {
        const playPromise = audioEl.play();
        if (playPromise && playPromise.catch) {
          playPromise.catch(() => {
            // Autoplay browser gesture policy fallback
          });
        }
      } else {
        audioEl.pause();
      }
    } else {
      // Simulated playback timer for metadata-only tracks
      audioEl.pause();
      if (pb.isPlaying) {
        if (!state.simTimer) {
          state.simTimer = setInterval(() => {
            const curSong = state.data?.playback?.currentSong;
            if (!curSong || !state.data?.playback?.isPlaying || curSong.hasAudio) {
              stopSimTimer();
              return;
            }
            state.simElapsed += 0.25;
            updateProgressUI(state.simElapsed, curSong.durationSec);
            if (state.simElapsed >= curSong.durationSec) {
              state.simElapsed = 0;
              handleTrackEnded();
            }
          }, 250);
        }
      } else {
        stopSimTimer();
      }
    }
  }

  async function handleTrackEnded() {
    try {
      const res = await apiPost('/api/playback/next', { autoEnded: true });
      if (res.state) {
        // Force reset even if repeat-one replays same song
        state.loadedSongId = null;
        applyState(res.state);
      }
    } catch (err) {
      console.error(err);
    }
  }

  audioEl.addEventListener('timeupdate', () => {
    const song = state.data?.playback?.currentSong;
    if (!song || !song.hasAudio) return;
    const total = Number.isFinite(audioEl.duration) && audioEl.duration > 0 ? audioEl.duration : song.durationSec;
    updateProgressUI(audioEl.currentTime, total);
  });

  audioEl.addEventListener('ended', () => {
    handleTrackEnded();
  });

  // ==================== STATE SYNC & NAVIGATION ====================
  async function fetchFullState() {
    const data = await api('/api/state');
    applyState(data);
  }

  function applyState(newState) {
    state.data = newState;
    const preserveSort = state.view === 'library' && state.lastSortStats !== null;
    if (!preserveSort) {
      state.sortedSongs = null;
      state.lastSortStats = null;
    }
    syncAudioPlayback();
    renderAll();
    if (preserveSort) {
      runSort(true);
    }
    if (state.view === 'dsa') {
      loadDsaInspect();
    }
  }

  function navigateTo(view, playlistId = null, pushHistory = true) {
    state.view = view;
    state.activePlaylistViewId = playlistId;

    if (pushHistory) {
      state.navHistory = state.navHistory.slice(0, state.navIndex + 1);
      state.navHistory.push({ view, playlistId });
      state.navIndex = state.navHistory.length - 1;
    }

    document.getElementById('stage-scroll').scrollTop = 0;
    renderAll();

    if (view === 'dsa') {
      loadDsaInspect();
    } else if (view === 'benchmarks' && !state.benchData) {
      runBenchmarks();
    }
  }

  function updateNavButtons() {
    document.getElementById('btn-nav-back').disabled = state.navIndex <= 0;
    document.getElementById('btn-nav-forward').disabled = state.navIndex >= state.navHistory.length - 1;
    document.getElementById('btn-home').classList.toggle('active', state.view === 'home');
  }

  // ==================== RENDERERS ====================
  function renderAll() {
    if (!state.data) return;
    updateNavButtons();
    renderTopBadges();
    renderSidebar();
    renderMainStage();
    renderRightPanel();
    renderPlayerBar();
  }

  function renderTopBadges() {
    const undoCount = state.data.undoStack ? state.data.undoStack.length : 0;
    const undoBadge = document.getElementById('undo-count-badge');
    const undoBtn = document.getElementById('btn-undo-top');
    if (undoCount > 0) {
      undoBadge.textContent = undoCount;
      undoBadge.classList.remove('hidden');
      undoBtn.title = `Undo: ${state.data.undoStack[0].label} (${undoCount} in Undo Stack)`;
    } else {
      undoBadge.classList.add('hidden');
      undoBtn.title = 'Undo Stack is empty';
    }

    const qCount = (state.data.regularQueue?.length || 0) + (state.data.priorityQueue?.length || 0);
    const qPill = document.getElementById('queue-count-pill');
    if (qCount > 0) {
      qPill.textContent = qCount;
      qPill.classList.remove('hidden');
    } else {
      qPill.classList.add('hidden');
    }
  }

  function renderSidebar() {
    const list = document.getElementById('sidebar-list');
    const lib = state.data.library || [];
    const playlists = state.data.playlists || [];
    const likedCount = lib.filter(s => s.liked).length;
    const activePlPlaying = state.data.playback?.activePlaylistId;

    let html = '';

    if (state.sidebarFilter === 'all' || state.sidebarFilter === 'playlists') {
      html += `
        <button class="lib-item ${state.view === 'liked' ? 'active' : ''}" data-nav="liked">
          <div class="lib-art lib-art-liked">
            <svg viewBox="0 0 16 16" width="20" height="20"><path fill="#fff" d="M15.724 4.22A4.313 4.313 0 0 0 12.192.814a4.269 4.269 0 0 0-3.622 1.13.837.837 0 0 1-1.14 0 4.272 4.272 0 0 0-6.21 5.855l5.916 7.05a1.128 1.128 0 0 0 1.727 0l5.916-7.05a4.228 4.228 0 0 0 .945-3.577z"/></svg>
          </div>
          <div class="lib-item-text">
            <div class="lib-item-title">Liked Songs</div>
            <div class="lib-item-sub"><span class="pin-icon">&#9733;</span> Playlist &bull; ${likedCount} songs</div>
          </div>
        </button>

        <button class="lib-item ${state.view === 'library' ? 'active' : ''}" data-nav="library">
          <div class="lib-art lib-art-all">
            <svg viewBox="0 0 24 24" width="22" height="22"><path fill="#fff" d="M12 3v10.55c-.59-.34-1.27-.55-2-.55-2.21 0-4 1.79-4 4s1.79 4 4 4 4-1.79 4-4V7h4V3h-6z"/></svg>
          </div>
          <div class="lib-item-text">
            <div class="lib-item-title">All Music Library</div>
            <div class="lib-item-sub">BST Indexed &bull; ${lib.length} songs</div>
          </div>
        </button>
      `;

      for (const pl of playlists) {
        const isActive = state.view === 'playlist' && state.activePlaylistViewId === pl.id;
        const isPlayingPl = activePlPlaying === pl.id && state.data.playback?.isPlaying;
        html += `
          <button class="lib-item ${isActive ? 'active' : ''} ${isPlayingPl ? 'playing' : ''}" data-nav="playlist" data-pl-id="${pl.id}">
            <div class="lib-art">${playlistMosaicHtml(pl)}</div>
            <div class="lib-item-text">
              <div class="lib-item-title">${esc(pl.name)}</div>
              <div class="lib-item-sub">Playlist &bull; ${pl.trackCount} songs</div>
            </div>
          </button>
        `;
      }
    }

    if (state.sidebarFilter === 'all' || state.sidebarFilter === 'dsa') {
      if (state.sidebarFilter === 'all') {
        html += `<div class="sidebar-section-divider"></div>`;
      }
      html += `
        <button class="lib-item ${state.view === 'dsa' ? 'active' : ''}" data-nav="dsa">
          <div class="lib-art lib-art-dsa">
            <svg viewBox="0 0 16 16" width="20" height="20"><path fill="#fff" d="M8 1a2 2 0 1 0 0 4 2 2 0 0 0 0-4zM3 11a2 2 0 1 0 0 4 2 2 0 0 0 0-4zm10 0a2 2 0 1 0 0 4 2 2 0 0 0 0-4zM7.25 5.4v2.35H3.75v2.85h1.5V9.25h5.5v1.35h1.5V7.75h-3.5V5.4h-1.5z"/></svg>
          </div>
          <div class="lib-item-text">
            <div class="lib-item-title">DSA Inspector</div>
            <div class="lib-item-sub">6 Live C++ Structures</div>
          </div>
        </button>

        <button class="lib-item ${state.view === 'benchmarks' ? 'active' : ''}" data-nav="benchmarks">
          <div class="lib-art lib-art-bench">
            <svg viewBox="0 0 16 16" width="20" height="20"><path fill="#fff" d="M1 14V2h1.5v10.5H15V14H1zm3-3V7h2v4H4zm3.5 0V4.5h2V11h-2zm3.5 0V2.5h2V11h-2z"/></svg>
          </div>
          <div class="lib-item-text">
            <div class="lib-item-title">Benchmarks Lab</div>
            <div class="lib-item-sub">Sort &amp; Search Timing</div>
          </div>
        </button>
      `;
    }

    list.innerHTML = html;
  }

  function setStageGradient(hexColor) {
    const grad = document.getElementById('stage-gradient');
    grad.style.background = `radial-gradient(ellipse at 20% 0%, ${hexColor}66 0%, rgba(255, 122, 24, 0.22) 38%, rgba(59, 130, 246, 0.16) 70%, rgba(8, 9, 13, 0) 100%)`;
  }

  function renderMainStage() {
    const container = document.getElementById('main-view-content');
    switch (state.view) {
      case 'home':
        setStageGradient('#ff7a18');
        container.innerHTML = buildHomeView();
        break;
      case 'library':
        setStageGradient('#3b82f6');
        container.innerHTML = buildLibraryView(false);
        break;
      case 'liked':
        setStageGradient('#3b82f6');
        container.innerHTML = buildLibraryView(true);
        break;
      case 'playlist': {
        const pl = playlistById(state.activePlaylistViewId);
        setStageGradient(pl ? pl.accentColor : '#ff7a18');
        container.innerHTML = buildPlaylistView(pl);
        break;
      }
      case 'search':
        setStageGradient('#1d4ed8');
        container.innerHTML = buildSearchView();
        break;
      case 'dsa':
        setStageGradient('#3b82f6');
        container.innerHTML = buildDsaView();
        break;
      case 'benchmarks':
        setStageGradient('#ff7a18');
        container.innerHTML = buildBenchmarksView();
        if (state.benchData) {
          requestAnimationFrame(() => drawBenchmarkCharts(state.benchData.points));
        }
        break;
    }
  }

  function buildTrackTableHtml(songs, options = {}) {
    const { playlistId = null, allowReorder = false, allowRemoveFromPlaylist = false, allowDeleteSong = true } = options;
    const pb = state.data.playback || {};

    if (!songs || songs.length === 0) {
      return `<div style="padding:36px 12px;text-align:center;color:var(--text-secondary);">No tracks found here yet.</div>`;
    }

    let rows = '';
    songs.forEach((song, idx) => {
      const isCurr = pb.currentSongId === song.id;
      const isCurrPlaying = isCurr && pb.isPlaying;
      rows += `
        <div class="track-row ${isCurr ? 'playing' : ''}" data-song-id="${song.id}" data-row-idx="${idx}">
          <div class="col-idx">
            ${isCurr
              ? `<div class="eq-bars ${isCurrPlaying ? '' : 'paused'}"><span></span><span></span><span></span></div>`
              : `<span class="idx-num">${idx + 1}</span>`
            }
            <button class="idx-play-btn" data-action="play-track" data-song-id="${song.id}" data-pl-id="${playlistId ?? -1}" title="Play">
              ${isCurrPlaying ? PAUSE_SVG : PLAY_SVG}
            </button>
          </div>

          <div class="col-title">
            <div class="track-art-sm">${coverSvg(song.coverColor, song.title, '100%', song.artworkUrl)}</div>
            <div class="track-text">
              <div class="track-name">
                ${esc(song.title)}
                <span class="mode-pill ${song.hasAudio ? 'audio' : 'sim'}" style="margin-left:6px">${song.hasAudio ? 'AUDIO' : 'SIM'}</span>
              </div>
              <div class="track-artist">${esc(song.artist)}</div>
            </div>
          </div>

          <div class="col-album">${esc(song.album)}</div>

          <div class="col-genre"><span class="genre-badge">${esc(song.genre)}</span></div>

          <div class="col-actions">
            ${allowReorder ? `
              <button class="row-icon-btn" data-action="pl-move-up" data-pl-id="${playlistId}" data-idx="${idx}" title="Move Up (Doubly LL)" ${idx === 0 ? 'disabled style="opacity:0.3"' : ''}>&#9650;</button>
              <button class="row-icon-btn" data-action="pl-move-down" data-pl-id="${playlistId}" data-idx="${idx}" title="Move Down (Doubly LL)" ${idx === songs.length - 1 ? 'disabled style="opacity:0.3"' : ''}>&#9660;</button>
            ` : ''}
            <button class="row-icon-btn ${song.liked ? 'liked' : ''}" data-action="toggle-like" data-song-id="${song.id}" title="${song.liked ? 'Remove from Liked Songs' : 'Save to Liked Songs'}">
              ${song.liked ? CHECK_FILLED_SVG : PLUS_CIRCLE_SVG}
            </button>
            <button class="row-icon-btn" data-action="enqueue-reg" data-song-id="${song.id}" title="Add to Queue (FIFO)">+Q</button>
            <button class="row-icon-btn priority-btn" data-action="open-priority-menu" data-song-id="${song.id}" title="Play with Priority (Max-Heap)">&#9733;</button>
            <button class="row-icon-btn" data-action="open-song-menu" data-song-id="${song.id}" data-pl-id="${playlistId ?? ''}" data-idx="${idx}" data-allow-remove="${allowRemoveFromPlaylist ? '1' : '0'}" data-allow-delete="${allowDeleteSong ? '1' : '0'}" title="More options">&middot;&middot;&middot;</button>
          </div>

          <div class="col-dur">${formatTime(song.durationSec)}</div>
        </div>
      `;
    });

    return `
      <div class="track-table-head">
        <div style="text-align:center">#</div>
        <div>Title</div>
        <div class="col-album">Album</div>
        <div class="col-genre">Genre</div>
        <div style="text-align:right">Actions</div>
        <div style="text-align:right">&#9201;</div>
      </div>
      <div class="track-table-body">${rows}</div>
    `;
  }

  function buildHomeView() {
    const lib = state.data.library || [];
    const playlists = state.data.playlists || [];
    const hr = new Date().getHours();
    const greeting = hr < 12 ? 'Good morning' : hr < 18 ? 'Good afternoon' : 'Good evening';

    // Quick-access 6-card grid just like Spotify Home
    const quickItems = [
      {
        title: 'Liked Songs',
        art: `<div class="lib-art-liked" style="width:100%;height:100%;display:flex;align-items:center;justify-content:center;"><svg viewBox="0 0 16 16" width="22" height="22"><path fill="#fff" d="M15.724 4.22A4.313 4.313 0 0 0 12.192.814a4.269 4.269 0 0 0-3.622 1.13.837.837 0 0 1-1.14 0 4.272 4.272 0 0 0-6.21 5.855l5.916 7.05a1.128 1.128 0 0 0 1.727 0l5.916-7.05a4.228 4.228 0 0 0 .945-3.577z"/></svg></div>`,
        nav: 'liked',
        playAction: () => lib.find(s => s.liked)?.id
      },
      {
        title: 'All Music Library',
        art: `<div class="lib-art-all" style="width:100%;height:100%;display:flex;align-items:center;justify-content:center;"><svg viewBox="0 0 24 24" width="22" height="22"><path fill="#fff" d="M12 3v10.55c-.59-.34-1.27-.55-2-.55-2.21 0-4 1.79-4 4s1.79 4 4 4 4-1.79 4-4V7h4V3h-6z"/></svg></div>`,
        nav: 'library',
        playAction: () => lib[0]?.id
      },
      ...playlists.slice(0, 4).map(pl => ({
        title: pl.name,
        art: playlistMosaicHtml(pl),
        nav: 'playlist',
        plId: pl.id
      }))
    ];

    const filteredSongs = state.homeFilter === 'audio' ? lib.filter(s => s.hasAudio) : lib;

    return `
      <div class="home-pills">
        <button class="chip ${state.homeFilter === 'all' ? 'active' : ''}" data-home-filter="all">All</button>
        <button class="chip ${state.homeFilter === 'music' ? 'active' : ''}" data-home-filter="music">Music</button>
        <button class="chip ${state.homeFilter === 'playlists' ? 'active' : ''}" data-home-filter="playlists">Playlists</button>
        <button class="chip ${state.homeFilter === 'audio' ? 'active' : ''}" data-home-filter="audio">Real Audio (WAV/MP3)</button>
      </div>

      <h1 class="greeting-title">${greeting}</h1>

      <div class="quick-grid">
        ${quickItems.map(item => `
          <div class="quick-card" data-nav="${item.nav}" ${item.plId ? `data-pl-id="${item.plId}"` : ''}>
            <div class="quick-card-art">${item.art}</div>
            <div class="quick-card-title">${esc(item.title)}</div>
            <button class="quick-play-fab" data-action="${item.plId ? 'play-playlist' : 'play-track'}" ${item.plId ? `data-pl-id="${item.plId}"` : `data-song-id="${item.playAction ? (item.playAction() || '') : ''}"`} title="Play">
              ${PLAY_SVG}
            </button>
          </div>
        `).join('')}
      </div>

      ${(state.homeFilter === 'all' || state.homeFilter === 'playlists') ? `
        <div class="section-header">
          <h2 class="section-title">Made For Abdullah &amp; Team</h2>
          <button class="section-link" id="btn-home-create-pl">+ Create Playlist</button>
        </div>
        <div class="card-shelf">
          ${playlists.map(pl => `
            <div class="media-card" data-nav="playlist" data-pl-id="${pl.id}">
              <div class="media-card-art-wrap">
                ${playlistMosaicHtml(pl)}
                <button class="card-play-fab" data-action="play-playlist" data-pl-id="${pl.id}" title="Play ${esc(pl.name)}">${PLAY_SVG}</button>
              </div>
              <div class="media-card-title">${esc(pl.name)}</div>
              <div class="media-card-sub">${esc(pl.description || `${pl.trackCount} songs • Doubly Linked List`)}</div>
            </div>
          `).join('')}
        </div>
      ` : ''}

      ${(state.homeFilter !== 'playlists') ? `
        <div class="section-header">
          <h2 class="section-title">${state.homeFilter === 'audio' ? 'Real Local Audio Tracks' : 'Jump Back In'}</h2>
          <button class="section-link" data-nav="library">Show all (${lib.length})</button>
        </div>
        <div class="card-shelf">
          ${filteredSongs.slice(0, 6).map(song => `
            <div class="media-card" data-action="play-track" data-song-id="${song.id}" data-pl-id="-1">
              <div class="media-card-art-wrap">
                ${coverSvg(song.coverColor, song.title, '100%', song.artworkUrl)}
                <button class="card-play-fab" data-action="play-track" data-song-id="${song.id}" data-pl-id="-1" title="Play ${esc(song.title)}">${PLAY_SVG}</button>
              </div>
              <div class="media-card-title">${esc(song.title)}</div>
              <div class="media-card-sub">${esc(song.artist)} &bull; ${song.hasAudio ? 'Real Audio' : song.genre}</div>
            </div>
          `).join('')}
        </div>

        ${buildOnlineFeedShelvesHtml()}

        <div class="section-header">
          <h2 class="section-title">Local Library Preview</h2>
          <button class="section-link" data-nav="library">Open Sort &amp; Full Library</button>
        </div>
        ${buildTrackTableHtml(filteredSongs.slice(0, 8), { playlistId: -1 })}
      ` : ''}
    `;
  }

  function buildLibraryView(likedOnly) {
    const baseSongs = likedOnly
      ? (state.data.library || []).filter(s => s.liked)
      : (state.sortedSongs || state.data.library || []);
    const totalDur = baseSongs.reduce((acc, s) => acc + (s.durationSec || 0), 0);

    return `
      <div class="hero-header">
        <div class="hero-art ${likedOnly ? 'lib-art-liked' : 'lib-art-all'}">
          ${likedOnly
            ? `<svg viewBox="0 0 16 16" width="76" height="76"><path fill="#fff" d="M15.724 4.22A4.313 4.313 0 0 0 12.192.814a4.269 4.269 0 0 0-3.622 1.13.837.837 0 0 1-1.14 0 4.272 4.272 0 0 0-6.21 5.855l5.916 7.05a1.128 1.128 0 0 0 1.727 0l5.916-7.05a4.228 4.228 0 0 0 .945-3.577z"/></svg>`
            : `<svg viewBox="0 0 24 24" width="84" height="84"><path fill="#fff" d="M12 3v10.55c-.59-.34-1.27-.55-2-.55-2.21 0-4 1.79-4 4s1.79 4 4 4 4-1.79 4-4V7h4V3h-6z"/></svg>`
          }
        </div>
        <div class="hero-meta">
          <div class="hero-eyebrow">
            ${likedOnly ? 'PLAYLIST' : 'LOCAL MUSIC LIBRARY'}
            <span class="dsa-tag">BST Height: ${state.data.stats?.bstHeight ?? 0}</span>
          </div>
          <h1 class="hero-title">${likedOnly ? 'Liked Songs' : 'Your Music Library'}</h1>
          <div class="hero-desc">${likedOnly ? 'Your saved favorites across the SoundSpace library.' : 'Stored in manual C++ DynamicArray & indexed by Title in a manual Binary Search Tree.'}</div>
          <div class="hero-stats">Team SoundSpace &bull; <span>${baseSongs.length} songs, ${formatDurationLong(totalDur)}</span></div>
        </div>
      </div>

      <div class="action-bar">
        <button class="big-play-btn" data-action="play-track" data-song-id="${baseSongs[0]?.id || ''}" data-pl-id="-1" title="Play">
          ${PLAY_SVG}
        </button>
        <button class="btn-spotify-green" id="btn-open-add-song">+ Add Song / Audio</button>
        <button class="btn-secondary" data-nav="dsa">Inspect BST &amp; DSA</button>
        <button class="btn-secondary" data-nav="benchmarks">Compare Sort Speeds</button>
      </div>

      ${!likedOnly ? `
        <div class="algo-toolbar">
          <div class="algo-group">
            <span class="algo-label">Sort By</span>
            <select class="algo-select" id="select-sort-field">
              <option value="title" ${state.sortField === 'title' ? 'selected' : ''}>Title</option>
              <option value="artist" ${state.sortField === 'artist' ? 'selected' : ''}>Artist</option>
              <option value="album" ${state.sortField === 'album' ? 'selected' : ''}>Album</option>
              <option value="genre" ${state.sortField === 'genre' ? 'selected' : ''}>Genre</option>
            </select>
          </div>
          <div class="algo-group">
            <span class="algo-label">Algorithm</span>
            <select class="algo-select" id="select-sort-algo">
              <option value="merge" ${state.sortAlgo === 'merge' ? 'selected' : ''}>Merge Sort O(n log n)</option>
              <option value="insertion" ${state.sortAlgo === 'insertion' ? 'selected' : ''}>Insertion Sort O(n²)</option>
              <option value="bubble" ${state.sortAlgo === 'bubble' ? 'selected' : ''}>Bubble Sort O(n²)</option>
              <option value="bst" ${state.sortAlgo === 'bst' ? 'selected' : ''}>BST In-Order (Title)</option>
            </select>
          </div>
          <div class="algo-group">
            <select class="algo-select" id="select-sort-order">
              <option value="asc" ${state.sortOrder === 'asc' ? 'selected' : ''}>A &rarr; Z</option>
              <option value="desc" ${state.sortOrder === 'desc' ? 'selected' : ''}>Z &rarr; A</option>
            </select>
          </div>
          <button class="btn-secondary" id="btn-run-sort" style="height:32px;font-size:12px;">Apply Sort</button>
          ${state.lastSortStats ? `
            <div class="telemetry-pill">
              ${esc(state.lastSortStats.algorithm)} &bull; ${state.lastSortStats.elapsedUs} &micro;s &bull; ${state.lastSortStats.comparisons} comps
            </div>
          ` : ''}
        </div>
      ` : ''}

      ${buildTrackTableHtml(baseSongs, { playlistId: -1 })}
    `;
  }

  function buildPlaylistView(pl) {
    if (!pl) {
      return `<div style="padding:40px;text-align:center;">Playlist not found. <button class="btn-secondary" data-nav="home">Go Home</button></div>`;
    }
    const songs = (pl.trackIds || []).map(id => songById(id)).filter(Boolean);
    const librarySongs = state.data.library || [];
    const undoTop = state.data.undoStack?.[0];

    return `
      <div class="hero-header">
        <div class="hero-art">${playlistMosaicHtml(pl)}</div>
        <div class="hero-meta">
          <div class="hero-eyebrow">
            PUBLIC PLAYLIST
            <span class="dsa-tag">Doubly Linked List (${pl.trackCount} nodes)</span>
          </div>
          <h1 class="hero-title">${esc(pl.name)}</h1>
          <div class="hero-desc">${esc(pl.description || 'Ordered tracklist powered by manual C++ DoublyLinkedList with O(1) prev/next traversal.')}</div>
          <div class="hero-stats">Team SoundSpace &bull; <span>${songs.length} songs, ${formatDurationLong(pl.totalDurationSec)}</span></div>
        </div>
      </div>

      <div class="action-bar">
        <button class="big-play-btn" data-action="play-playlist" data-pl-id="${pl.id}" title="Play Playlist">
          ${PLAY_SVG}
        </button>
        <div style="display:flex;align-items:center;gap:8px;">
          <select class="algo-select" id="select-add-to-pl">
            <option value="">+ Add song to playlist...</option>
            ${librarySongs.map(s => `<option value="${s.id}">${esc(s.title)} — ${esc(s.artist)}</option>`).join('')}
          </select>
          <button class="btn-spotify-green" id="btn-add-selected-to-pl" data-pl-id="${pl.id}">Add</button>
        </div>
        ${undoTop ? `<button class="btn-secondary" id="btn-pl-undo" title="${esc(undoTop.label)}">Undo: ${esc(undoTop.label.length > 26 ? undoTop.label.slice(0, 25) + '…' : undoTop.label)}</button>` : ''}
        <button class="btn-danger-outline" id="btn-delete-pl" data-pl-id="${pl.id}" style="margin-left:auto;">Delete Playlist</button>
      </div>

      ${buildTrackTableHtml(songs, {
        playlistId: pl.id,
        allowReorder: true,
        allowRemoveFromPlaylist: true,
        allowDeleteSong: false
      })}
    `;
  }

  function buildSearchView() {
    const genres = [
      { name: 'Pop', color: '#e8115b' },
      { name: 'Electronic', color: '#1e3264' },
      { name: 'Lo-Fi', color: '#006450' },
      { name: 'Hip-Hop', color: '#ba5d07' },
      { name: 'Rock', color: '#e13300' },
      { name: 'Jazz', color: '#0d73ec' },
      { name: 'Indie', color: '#27856a' },
      { name: 'Classical', color: '#8d67ab' }
    ];

    const hasQuery = state.searchQuery.trim().length > 0;
    const results = state.searchResults || [];
    const topHit = results[0] || null;

    return `
      <div class="algo-toolbar">
        <div class="algo-group">
          <span class="algo-label">Search Engine</span>
          <select class="algo-select" id="select-search-mode">
            <option value="linear" ${state.searchMode === 'linear' ? 'selected' : ''}>Linear Search O(n) — Partial Text</option>
            <option value="binary" ${state.searchMode === 'binary' ? 'selected' : ''}>Binary Search O(log n) — Exact Sorted</option>
            <option value="bst" ${state.searchMode === 'bst' ? 'selected' : ''}>BST Index — Exact Title</option>
          </select>
        </div>
        <div class="algo-group">
          <span class="algo-label">Field</span>
          <select class="algo-select" id="select-search-field" ${state.searchMode === 'bst' ? 'disabled' : ''}>
            ${state.searchMode === 'linear' ? `<option value="all" ${state.searchField === 'all' ? 'selected' : ''}>All Fields</option>` : ''}
            <option value="title" ${state.searchField === 'title' ? 'selected' : ''}>Title</option>
            <option value="artist" ${state.searchField === 'artist' ? 'selected' : ''}>Artist</option>
            <option value="album" ${state.searchField === 'album' ? 'selected' : ''}>Album</option>
            <option value="genre" ${state.searchField === 'genre' ? 'selected' : ''}>Genre</option>
          </select>
        </div>
        ${state.lastSearchStats ? `
          <div class="telemetry-pill">
            ${esc(state.lastSearchStats.algorithm)} &bull; ${state.lastSearchStats.elapsedUs} &micro;s &bull; ${state.lastSearchStats.comparisons} comps &bull; ${results.length} hit(s)
          </div>
        ` : `<div class="telemetry-pill">Type in the top search bar or click a genre</div>`}
      </div>

      ${!hasQuery ? `
        <h2 class="section-title" style="margin-top:8px;">Browse all</h2>
        <div class="browse-grid">
          ${genres.map(g => `
            <div class="genre-card" style="background:${g.color}" data-browse-genre="${g.name}">
              <div class="genre-card-title">${g.name}</div>
              <div class="genre-card-deco">${g.name[0]}</div>
            </div>
          `).join('')}
        </div>
      ` : `
        ${results.length === 0 ? `
          <div style="padding:22px 14px;background:rgba(255,255,255,0.03);border-radius:8px;margin-bottom:20px;">
            <h3 style="font-size:16px;margin-bottom:4px;">No local library matches for "${esc(state.searchQuery)}"</h3>
            <p style="color:var(--text-secondary);font-size:13px;">
              ${state.searchMode === 'linear'
                ? 'Searching the live online catalog (iTunes + Audius) below...'
                : 'Binary Search & BST match exact full field values. Check the live online results below or switch to Linear Search.'}
            </p>
          </div>
        ` : `
          <div class="search-top-grid">
            <div>
              <h2 class="section-title" style="margin-bottom:12px;">Top local result</h2>
              <div class="top-result-card" data-action="play-track" data-song-id="${topHit.id}" data-pl-id="-1">
                <div class="top-result-art">${coverSvg(topHit.coverColor, topHit.title, '100%', topHit.artworkUrl)}</div>
                <div class="top-result-title">${esc(topHit.title)}</div>
                <div style="color:var(--text-secondary);font-size:13.5px;">
                  <span class="genre-badge" style="margin-right:6px;">Song</span>
                  ${esc(topHit.artist)} &bull; ${esc(topHit.album)}
                </div>
                <button class="card-play-fab" data-action="play-track" data-song-id="${topHit.id}" data-pl-id="-1">${PLAY_SVG}</button>
              </div>
            </div>
            <div>
              <h2 class="section-title" style="margin-bottom:12px;">Local Library (${results.length})</h2>
              ${buildTrackTableHtml(results.slice(0, 6), { playlistId: -1 })}
            </div>
          </div>
          ${results.length > 6 ? `
            <h2 class="section-title" style="margin-bottom:12px;">All Local Matches</h2>
            ${buildTrackTableHtml(results, { playlistId: -1 })}
          ` : ''}
        `}

        ${buildOnlineSearchSectionHtml()}
      `}
    `;
  }

  // ==================== DSA INSPECTOR VIEW ====================
  async function loadDsaInspect() {
    try {
      state.dsaInspect = await api('/api/dsa/inspect');
      if (state.view === 'dsa') {
        document.getElementById('main-view-content').innerHTML = buildDsaView();
      }
    } catch (err) {
      console.error(err);
    }
  }

  function renderHeapSvg(heapArr) {
    if (!heapArr || heapArr.length === 0) {
      return `<div style="padding:18px;text-align:center;color:var(--text-secondary);">Priority Heap is empty. Click &#9733; on any track to push into Max-Heap!</div>`;
    }
    const maxDraw = Math.min(heapArr.length, 15);
    const width = 520;
    const levelH = 66;
    const levels = Math.floor(Math.log2(maxDraw)) + 1;
    const height = Math.max(90, levels * levelH + 26);

    const coords = [];
    for (let i = 0; i < maxDraw; i++) {
      const depth = Math.floor(Math.log2(i + 1));
      const levelStart = (1 << depth) - 1;
      const posInLevel = i - levelStart;
      const countInLevel = 1 << depth;
      const x = ((posInLevel + 0.5) / countInLevel) * width;
      const y = depth * levelH + 34;
      coords.push({ x, y });
    }

    let edges = '';
    for (let i = 1; i < maxDraw; i++) {
      const p = Math.floor((i - 1) / 2);
      edges += `<line x1="${coords[p].x}" y1="${coords[p].y}" x2="${coords[i].x}" y2="${coords[i].y}" stroke="rgba(255,255,255,0.22)" stroke-width="2" />`;
    }

    let nodes = '';
    for (let i = 0; i < maxDraw; i++) {
      const item = heapArr[i];
      const { x, y } = coords[i];
      const shortT = item.title.length > 11 ? item.title.slice(0, 10) + '…' : item.title;
      nodes += `
        <g>
          <circle cx="${x}" cy="${y}" r="22" fill="${i === 0 ? '#ff7a18' : '#151823'}" stroke="${i === 0 ? '#ffffff' : '#3b82f6'}" stroke-width="2" />
          <text x="${x}" y="${y - 2}" text-anchor="middle" fill="${i === 0 ? '#050507' : '#ffb067'}" font-family="JetBrains Mono, monospace" font-size="11" font-weight="800">P${item.priority}</text>
          <text x="${x}" y="${y + 11}" text-anchor="middle" fill="${i === 0 ? '#000' : '#ccc'}" font-size="8.5" font-weight="600">[${i}]</text>
          <text x="${x}" y="${y + 34}" text-anchor="middle" fill="#b3b3b3" font-size="9.5">${esc(shortT)}</text>
        </g>
      `;
    }

    return `<svg viewBox="0 0 ${width} ${height}" width="100%" style="max-height:240px;">${edges}${nodes}</svg>`;
  }

  function renderBstSvg(bst) {
    if (!bst || !bst.nodes || bst.nodes.length === 0) {
      return `<div style="padding:18px;text-align:center;color:var(--text-secondary);">BST is empty.</div>`;
    }
    const map = new Map();
    bst.nodes.forEach(n => map.set(n.songId, n));

    // Compute in-order x positions for clean non-overlapping BST tree rendering
    const positions = new Map();
    let orderIdx = 0;
    let maxDepth = 0;
    function layout(id, depth) {
      if (id === -1 || !map.has(id)) return;
      const node = map.get(id);
      if (depth > maxDepth) maxDepth = depth;
      layout(node.leftSongId, depth + 1);
      positions.set(id, { col: orderIdx++, depth });
      layout(node.rightSongId, depth + 1);
    }
    layout(bst.rootSongId, 0);

    const colW = 68;
    const rowH = 58;
    const width = Math.max(620, orderIdx * colW + 40);
    const height = Math.max(180, (maxDepth + 1) * rowH + 54);

    let edges = '';
    let circles = '';
    positions.forEach((pos, id) => {
      const node = map.get(id);
      const x = pos.col * colW + 38;
      const y = pos.depth * rowH + 34;

      if (node.leftSongId !== -1 && positions.has(node.leftSongId)) {
        const lp = positions.get(node.leftSongId);
        edges += `<line x1="${x}" y1="${y}" x2="${lp.col * colW + 38}" y2="${lp.depth * rowH + 34}" stroke="rgba(255,122,24,0.55)" stroke-width="1.8" />`;
      }
      if (node.rightSongId !== -1 && positions.has(node.rightSongId)) {
        const rp = positions.get(node.rightSongId);
        edges += `<line x1="${x}" y1="${y}" x2="${rp.col * colW + 38}" y2="${rp.depth * rowH + 34}" stroke="rgba(59,130,246,0.55)" stroke-width="1.8" />`;
      }

      const label = node.title.length > 10 ? node.title.slice(0, 9) + '…' : node.title;
      const isRoot = id === bst.rootSongId;
      circles += `
        <g>
          <rect x="${x - 30}" y="${y - 16}" width="60" height="32" rx="6" fill="${isRoot ? '#ff7a18' : '#151823'}" stroke="${isRoot ? '#fff' : 'rgba(255,255,255,0.22)'}" stroke-width="1.5" />
          <text x="${x}" y="${y - 2}" text-anchor="middle" fill="${isRoot ? '#000' : '#fff'}" font-size="9" font-weight="700">${esc(label)}</text>
          <text x="${x}" y="${y + 10}" text-anchor="middle" fill="${isRoot ? '#111' : '#888'}" font-family="JetBrains Mono, monospace" font-size="8">#${node.songId}</text>
        </g>
      `;
    });

    return `<svg viewBox="0 0 ${width} ${height}" width="${width}" height="${height}">${edges}${circles}</svg>`;
  }

  function buildDsaView() {
    const d = state.dsaInspect;
    if (!d) {
      return `<div style="padding:40px;text-align:center;color:var(--text-secondary);">Loading live C++ Data Structures...</div>`;
    }

    return `
      <div class="section-header">
        <div>
          <h1 class="greeting-title" style="margin-bottom:4px;">Live C++ DSA Inspector</h1>
          <p style="color:var(--text-secondary);font-size:13.5px;">Real-time internal snapshot of all 6 manually implemented C++ data structures powering SoundSpace.</p>
        </div>
        <button class="btn-spotify-green" id="btn-refresh-dsa">Refresh Live State</button>
      </div>

      <div class="dsa-grid">
        <!-- 1. Doubly Linked List -->
        <div class="dsa-card full-span">
          <div class="dsa-card-head">
            <div class="dsa-card-title">1. Doubly Linked List — Active Playlist (${esc(d.doublyLinkedList.playlistName)})</div>
            <span class="dsa-meta-pill">${d.doublyLinkedList.size} Nodes &bull; prev &harr; next</span>
          </div>
          <div class="node-chain">
            <span class="null-pill">NULL</span>
            ${d.doublyLinkedList.nodes.map(n => `
              <span class="node-arrow">&harr;</span>
              <div class="node-box">
                <div class="node-box-idx">Node[${n.index}] #${n.songId}</div>
                <div class="node-box-val">${esc(n.title)}</div>
              </div>
            `).join('')}
            <span class="node-arrow">&harr;</span>
            <span class="null-pill">NULL</span>
          </div>
        </div>

        <!-- 2. Circular Linked List -->
        <div class="dsa-card full-span">
          <div class="dsa-card-head">
            <div class="dsa-card-title">2. Circular Linked List — Repeat-All Playback Ring</div>
            <span class="dsa-meta-pill">Repeat: ${esc(d.circularLinkedList.repeatMode.toUpperCase())} &bull; tail-&gt;next == head: ${d.circularLinkedList.tailLinksToHead ? 'TRUE' : 'FALSE'}</span>
          </div>
          <div class="node-chain">
            ${d.circularLinkedList.nodes.slice(0, 12).map(n => `
              <div class="node-box ${n.index === d.circularLinkedList.cursorIndex ? 'active-cursor' : ''}">
                <div class="node-box-idx">${n.index === d.circularLinkedList.cursorIndex ? 'CURSOR • ' : ''}[${n.index}]</div>
                <div class="node-box-val">${esc(n.title)}</div>
              </div>
              <span class="node-arrow">&rarr;</span>
            `).join('')}
            ${d.circularLinkedList.nodes.length > 12 ? `<span class="null-pill">+${d.circularLinkedList.nodes.length - 12} more</span><span class="node-arrow">&rarr;</span>` : ''}
            <span class="wrap-pill">&#8634; WRAPS TO HEAD [0]</span>
          </div>
        </div>

        <!-- 3. Priority Queue Max-Heap -->
        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">3. Priority Queue (Binary Max-Heap)</div>
            <span class="dsa-meta-pill">${d.priorityQueueHeap.size} items &bull; O(log n) push/pop</span>
          </div>
          <div class="svg-tree-wrap">${renderHeapSvg(d.priorityQueueHeap.heapArray)}</div>
        </div>

        <!-- 4. Regular FIFO Queue -->
        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">4. Regular Upcoming Queue (FIFO)</div>
            <span class="dsa-meta-pill">${d.queue.size} items &bull; front &rarr; rear</span>
          </div>
          ${d.queue.nodes.length === 0
            ? `<div style="padding:20px;color:var(--text-secondary);">Queue is empty. Click +Q on any song to enqueue.</div>`
            : `<div class="node-chain">
                 <span class="wrap-pill">FRONT</span>
                 ${d.queue.nodes.map(n => `
                   <span class="node-arrow">&rarr;</span>
                   <div class="node-box"><div class="node-box-idx">pos ${n.index}</div><div class="node-box-val">${esc(n.title)}</div></div>
                 `).join('')}
                 <span class="node-arrow">&rarr;</span>
                 <span class="null-pill">REAR</span>
               </div>`
          }
        </div>

        <!-- 5. Stacks -->
        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">5a. Playback History Stack (Previous)</div>
            <span class="dsa-meta-pill">${d.historyStack.size} frames &bull; LIFO</span>
          </div>
          <div class="stack-tower">
            ${d.historyStack.items.length === 0
              ? `<div style="color:var(--text-secondary);padding:10px 0;">Play or skip songs to push onto the History Stack.</div>`
              : d.historyStack.items.map((it, idx) => `
                  <div class="stack-slot">
                    <span>${esc(it.title)}</span>
                    <span class="dsa-tag">${idx === 0 ? 'TOP' : `#${idx}`}</span>
                  </div>
                `).join('')
            }
          </div>
        </div>

        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">5b. Edit Undo Stack (Playlist &amp; Queue)</div>
            <span class="dsa-meta-pill">${d.undoStack.size} actions &bull; LIFO</span>
          </div>
          <div class="stack-tower">
            ${d.undoStack.items.length === 0
              ? `<div style="color:var(--text-secondary);padding:10px 0;">Edit a playlist or queue to record undoable frames.</div>`
              : d.undoStack.items.map((it, idx) => `
                  <div class="stack-slot">
                    <span>${esc(it.label)}</span>
                    <span class="dsa-tag">${idx === 0 ? 'TOP' : esc(it.type)}</span>
                  </div>
                `).join('')
            }
          </div>
        </div>

        <!-- 6. Binary Search Tree -->
        <div class="dsa-card full-span">
          <div class="dsa-card-head">
            <div class="dsa-card-title">6. Binary Search Tree — Title Index</div>
            <span class="dsa-meta-pill">${d.binarySearchTree.size} Nodes &bull; Height ${d.binarySearchTree.height} &bull; In-Order Sorted</span>
          </div>
          <div class="svg-tree-wrap">${renderBstSvg(d.binarySearchTree)}</div>
        </div>
      </div>
    `;
  }

  // ==================== BENCHMARKS VIEW ====================
  async function runBenchmarks() {
    if (state.benchRunning) return;
    state.benchRunning = true;
    if (state.view === 'benchmarks') {
      document.getElementById('main-view-content').innerHTML = buildBenchmarksView();
    }
    try {
      const sizesEl = document.getElementById('select-bench-sizes');
      const fieldEl = document.getElementById('select-bench-field');
      const sizes = sizesEl ? sizesEl.value : '100,500,1000,2500,5000';
      const field = fieldEl ? fieldEl.value : 'title';
      state.benchData = await api(`/api/benchmarks?sizes=${encodeURIComponent(sizes)}&field=${encodeURIComponent(field)}`);
    } catch (err) {
      showToast('Benchmark failed: ' + err.message);
    } finally {
      state.benchRunning = false;
      if (state.view === 'benchmarks') {
        document.getElementById('main-view-content').innerHTML = buildBenchmarksView();
        if (state.benchData) {
          requestAnimationFrame(() => drawBenchmarkCharts(state.benchData.points));
        }
      }
    }
  }

  function buildBenchmarksView() {
    const pts = state.benchData?.points || [];
    return `
      <div class="section-header">
        <div>
          <h1 class="greeting-title" style="margin-bottom:4px;">Algorithm Benchmarks Lab</h1>
          <p style="color:var(--text-secondary);font-size:13.5px;">Timed inside C++ using Windows QueryPerformanceCounter across libraries of increasing size N.</p>
        </div>
        <div style="display:flex;gap:10px;">
          ${state.benchData ? `<button class="btn-secondary" id="btn-export-csv">Export CSV Report</button>` : ''}
          <button class="btn-spotify-green" id="btn-run-benchmarks" ${state.benchRunning ? 'disabled' : ''}>
            ${state.benchRunning ? 'Running C++ Timers...' : 'Run Benchmarks'}
          </button>
        </div>
      </div>

      <div class="algo-toolbar">
        <div class="algo-group">
          <span class="algo-label">Library Sizes (N)</span>
          <select class="algo-select" id="select-bench-sizes">
            <option value="100,500,1000,2000,3000">Fast (100 – 3,000)</option>
            <option value="100,500,1000,2500,5000" selected>Standard (100 – 5,000)</option>
            <option value="200,1000,2500,5000,8000">Heavy (200 – 8,000)</option>
          </select>
        </div>
        <div class="algo-group">
          <span class="algo-label">Key Field</span>
          <select class="algo-select" id="select-bench-field">
            <option value="title">Title</option>
            <option value="artist">Artist</option>
            <option value="album">Album</option>
            <option value="genre">Genre</option>
          </select>
        </div>
        <div class="telemetry-pill">Merge O(n log n) vs Insertion O(n²) &bull; Binary O(log n) vs Linear O(n)</div>
      </div>

      <div class="bench-charts-grid">
        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">Sorting Runtime (&micro;s) vs. Library Size</div>
            <span style="font-size:11.5px;"><span class="bench-green">&#9679; Merge</span> &nbsp; <span class="bench-red">&#9679; Insertion</span></span>
          </div>
          <canvas id="chart-sort" class="chart-canvas" width="520" height="250"></canvas>
        </div>

        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">Searching Runtime (&micro;s / query) vs. Size</div>
            <span style="font-size:11.5px;"><span class="bench-green">&#9679; Binary</span> &nbsp; <span class="bench-blue">&#9679; BST</span> &nbsp; <span class="bench-amber">&#9679; Linear</span></span>
          </div>
          <canvas id="chart-search" class="chart-canvas" width="520" height="250"></canvas>
        </div>
      </div>

      ${pts.length > 0 ? `
        <div class="dsa-card">
          <div class="dsa-card-head">
            <div class="dsa-card-title">Empirical Benchmark Results (Ready for Lab Report)</div>
          </div>
          <div style="overflow-x:auto;">
            <table class="bench-table">
              <thead>
                <tr>
                  <th>N (Songs)</th>
                  <th>Merge Sort (&micro;s)</th>
                  <th>Merge Comps</th>
                  <th>Insertion Sort (&micro;s)</th>
                  <th>Insertion Comps</th>
                  <th>Binary Search (&micro;s)</th>
                  <th>BST Search (&micro;s)</th>
                  <th>Linear Search (&micro;s)</th>
                </tr>
              </thead>
              <tbody>
                ${pts.map(p => `
                  <tr>
                    <td>${p.n.toLocaleString()}</td>
                    <td class="bench-green">${p.mergeSortUs.toFixed(1)}</td>
                    <td>${p.mergeSortComparisons.toLocaleString()}</td>
                    <td class="bench-red">${p.insertionSortUs.toFixed(1)}</td>
                    <td>${p.insertionSortComparisons.toLocaleString()}</td>
                    <td class="bench-green">${p.binarySearchUs.toFixed(2)}</td>
                    <td class="bench-blue">${p.bstSearchUs.toFixed(2)}</td>
                    <td class="bench-amber">${p.linearSearchUs.toFixed(2)}</td>
                  </tr>
                `).join('')}
              </tbody>
            </table>
          </div>
        </div>
      ` : ''}
    `;
  }

  function drawLineChart(canvasId, points, series) {
    const canvas = document.getElementById(canvasId);
    if (!canvas || !points || points.length === 0) return;
    const ctx = canvas.getContext('2d');
    const w = canvas.width;
    const h = canvas.height;
    const pad = { top: 20, right: 24, bottom: 36, left: 68 };

    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = '#121212';
    ctx.fillRect(0, 0, w, h);

    let maxY = 1;
    for (const p of points) {
      for (const s of series) {
        if (p[s.key] > maxY) maxY = p[s.key];
      }
    }
    maxY *= 1.12;

    const plotW = w - pad.left - pad.right;
    const plotH = h - pad.top - pad.bottom;

    // Horizontal grid lines
    ctx.strokeStyle = 'rgba(255,255,255,0.08)';
    ctx.lineWidth = 1;
    ctx.font = '11px JetBrains Mono, monospace';
    ctx.fillStyle = '#8a8a8a';
    for (let i = 0; i <= 4; i++) {
      const y = pad.top + (plotH * i) / 4;
      const val = maxY * (1 - i / 4);
      ctx.beginPath();
      ctx.moveTo(pad.left, y);
      ctx.lineTo(w - pad.right, y);
      ctx.stroke();
      ctx.textAlign = 'right';
      const fmtVal = val >= 1000000
        ? `${(val / 1000000).toFixed(1)}s`
        : val >= 1000
          ? `${(val / 1000).toFixed(1)}ms`
          : `${val.toFixed(0)}µs`;
      ctx.fillText(fmtVal, pad.left - 8, y + 4);
    }

    // X labels
    const xAt = (idx) => pad.left + (points.length === 1 ? plotW / 2 : (idx / (points.length - 1)) * plotW);
    const yAt = (val) => pad.top + plotH - (val / maxY) * plotH;

    ctx.textAlign = 'center';
    points.forEach((p, idx) => {
      ctx.fillStyle = '#8a8a8a';
      ctx.fillText(`N=${p.n}`, xAt(idx), h - 12);
    });

    // Draw series lines & points
    for (const s of series) {
      ctx.strokeStyle = s.color;
      ctx.lineWidth = 2.6;
      ctx.beginPath();
      points.forEach((p, idx) => {
        const x = xAt(idx);
        const y = yAt(p[s.key]);
        if (idx === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      });
      ctx.stroke();

      for (let idx = 0; idx < points.length; idx++) {
        const x = xAt(idx);
        const y = yAt(points[idx][s.key]);
        ctx.fillStyle = s.color;
        ctx.beginPath();
        ctx.arc(x, y, 4, 0, Math.PI * 2);
        ctx.fill();
      }
    }
  }

  function drawBenchmarkCharts(points) {
    drawLineChart('chart-sort', points, [
      { key: 'insertionSortUs', color: '#3b82f6' },
      { key: 'mergeSortUs', color: '#ff7a18' }
    ]);
    drawLineChart('chart-search', points, [
      { key: 'linearSearchUs', color: '#ffb067' },
      { key: 'bstSearchUs', color: '#60a5fa' },
      { key: 'binarySearchUs', color: '#ff7a18' }
    ]);
  }

  // ==================== RIGHT PANEL ====================
  function renderRightPanel() {
    const panel = document.getElementById('right-panel');
    panel.classList.toggle('hidden', !state.rightOpen);
    document.getElementById('btn-toggle-np').classList.toggle('active', state.rightOpen && state.rightTab === 'now-playing');
    document.getElementById('btn-toggle-queue').classList.toggle('active', state.rightOpen && state.rightTab === 'queue');

    document.querySelectorAll('.right-tab').forEach(btn => {
      btn.classList.toggle('active', btn.dataset.rtab === state.rightTab);
    });

    const body = document.getElementById('right-panel-body');
    const pb = state.data.playback || {};
    const curr = pb.currentSong;

    if (state.rightTab === 'now-playing') {
      if (!curr) {
        body.innerHTML = `<div style="padding:28px 0;color:var(--text-secondary);text-align:center;">Play any song to see details here.</div>`;
        return;
      }

      // Preview next track
      let nextTrack = null;
      let nextVia = 'Playlist / Library';
      if (state.data.priorityQueue?.length > 0) {
        nextTrack = songById(state.data.priorityQueue[0].songId);
        nextVia = `Priority Max-Heap (P${state.data.priorityQueue[0].priority})`;
      } else if (state.data.regularQueue?.length > 0) {
        nextTrack = songById(state.data.regularQueue[0]);
        nextVia = 'FIFO Queue';
      }

      body.innerHTML = `
        <div class="np-big-art">${coverSvg(curr.coverColor, curr.title, '100%', curr.artworkUrl)}</div>
        <div style="display:flex;align-items:flex-start;justify-content:space-between;gap:10px;">
          <div style="min-width:0;">
            <div style="font-size:20px;font-weight:800;line-height:1.2;">${esc(curr.title)}</div>
            <div style="font-size:14px;color:var(--text-secondary);margin-top:4px;">${esc(curr.artist)}</div>
          </div>
          <button class="icon-ghost-btn like-btn ${curr.liked ? 'liked' : ''}" data-action="toggle-like" data-song-id="${curr.id}">
            ${curr.liked ? CHECK_FILLED_SVG : PLUS_CIRCLE_SVG}
          </button>
        </div>

        <div class="np-card-box">
          <div class="np-card-box-title">
            <span>Premium Playback Engine</span>
            <span class="mode-pill ${curr.hasAudio ? 'audio' : 'sim'}">${curr.hasAudio ? 'LOSSLESS AUDIO' : 'SIMULATED'}</span>
          </div>
          <div class="np-credit-row"><span class="np-credit-key">Served via DSA</span><span style="color:var(--spotify-green);font-weight:700;">${esc(sourceLabel(pb.lastSource))}</span></div>
          <div class="np-credit-row"><span class="np-credit-key">Album</span><span>${esc(curr.album)}</span></div>
          <div class="np-credit-row"><span class="np-credit-key">Genre</span><span>${esc(curr.genre)}</span></div>
          <div class="np-credit-row"><span class="np-credit-key">Session Plays</span><span>${curr.playCount}</span></div>
        </div>

        <div class="np-card-box">
          <div class="np-card-box-title">
            <span>Next in queue</span>
            <button class="clear-link" id="btn-np-open-queue">Open queue</button>
          </div>
          ${nextTrack ? `
            <div class="queue-item" style="padding:4px 0;">
              <div class="queue-item-art">${coverSvg(nextTrack.coverColor, nextTrack.title, '100%', nextTrack.artworkUrl)}</div>
              <div class="queue-item-info">
                <div class="queue-item-title">${esc(nextTrack.title)}</div>
                <div class="queue-item-sub">${esc(nextVia)}</div>
              </div>
            </div>
          ` : `<div style="font-size:12.5px;color:var(--text-secondary);">Queue empty — next track follows ${pb.repeatMode === 'all' ? 'Circular LL Repeat-All' : 'current playlist'}.</div>`}
        </div>
      `;
      return;
    }

    if (state.rightTab === 'queue') {
      const prio = state.data.priorityQueue || [];
      const reg = state.data.regularQueue || [];

      body.innerHTML = `
        <div class="queue-section-title"><span>Now playing</span></div>
        ${curr ? `
          <div class="queue-item" style="background:rgba(30,215,96,0.1);">
            <div class="queue-item-art">${coverSvg(curr.coverColor, curr.title, '100%', curr.artworkUrl)}</div>
            <div class="queue-item-info">
              <div class="queue-item-title" style="color:var(--spotify-green);">${esc(curr.title)}</div>
              <div class="queue-item-sub">${esc(curr.artist)}</div>
            </div>
          </div>
        ` : `<div style="font-size:12.5px;color:var(--text-secondary);">Nothing playing</div>`}

        <div class="queue-section-title">
          <span>High Priority (Max-Heap &bull; ${prio.length})</span>
          ${prio.length > 0 ? `<button class="clear-link" id="btn-clear-prio">Clear</button>` : ''}
        </div>
        ${prio.length === 0
          ? `<div style="font-size:12px;color:var(--text-subdued);padding:4px 0;">Click &#9733; on any track to jump it to the front via Priority Heap.</div>`
          : prio.map(item => {
              const s = songById(item.songId);
              if (!s) return '';
              return `
                <div class="queue-item">
                  <div class="queue-item-art">${coverSvg(s.coverColor, s.title, '100%', s.artworkUrl)}</div>
                  <div class="queue-item-info">
                    <div class="queue-item-title">${esc(s.title)}</div>
                    <div class="queue-item-sub">${esc(s.artist)}</div>
                  </div>
                  <span class="prio-tag">P${item.priority}</span>
                  <button class="row-icon-btn danger" data-action="remove-prio" data-heap-idx="${item.heapIndex}" title="Remove from Heap">&times;</button>
                </div>
              `;
            }).join('')
        }

        <div class="queue-section-title">
          <span>Next in Queue (FIFO &bull; ${reg.length})</span>
          ${reg.length > 0 ? `<button class="clear-link" id="btn-clear-reg">Clear</button>` : ''}
        </div>
        ${reg.length === 0
          ? `<div style="font-size:12px;color:var(--text-subdued);padding:4px 0;">Click +Q on any track to add to the FIFO Queue.</div>`
          : reg.map((songId, idx) => {
              const s = songById(songId);
              if (!s) return '';
              return `
                <div class="queue-item">
                  <div class="queue-item-art">${coverSvg(s.coverColor, s.title, '100%', s.artworkUrl)}</div>
                  <div class="queue-item-info">
                    <div class="queue-item-title">${esc(s.title)}</div>
                    <div class="queue-item-sub">${esc(s.artist)}</div>
                  </div>
                  <div class="queue-item-btns">
                    <button class="row-icon-btn" data-action="q-up" data-idx="${idx}" ${idx === 0 ? 'disabled style="opacity:0.3"' : ''} title="Move Up">&#9650;</button>
                    <button class="row-icon-btn" data-action="q-down" data-idx="${idx}" ${idx === reg.length - 1 ? 'disabled style="opacity:0.3"' : ''} title="Move Down">&#9660;</button>
                    <button class="row-icon-btn danger" data-action="q-remove" data-idx="${idx}" title="Remove">&times;</button>
                  </div>
                </div>
              `;
            }).join('')
        }
      `;
      return;
    }

    // History Stack Tab
    const hist = state.data.historyStack || [];
    body.innerHTML = `
      <div class="queue-section-title"><span>Playback History (LIFO Stack &bull; ${hist.length})</span></div>
      <div style="font-size:12px;color:var(--text-secondary);margin-bottom:10px;">Pressing Previous pops the top track off this Stack.</div>
      ${hist.length === 0
        ? `<div style="font-size:12.5px;color:var(--text-subdued);padding:10px 0;">No tracks in history yet. Skip or switch tracks to populate the Stack.</div>`
        : hist.map((songId, idx) => {
            const s = songById(songId);
            if (!s) return '';
            return `
              <div class="queue-item" style="cursor:pointer;" data-action="play-track" data-song-id="${s.id}" data-pl-id="-1">
                <div class="queue-item-art">${coverSvg(s.coverColor, s.title, '100%', s.artworkUrl)}</div>
                <div class="queue-item-info">
                  <div class="queue-item-title">${esc(s.title)}</div>
                  <div class="queue-item-sub">${esc(s.artist)}</div>
                </div>
                ${idx === 0 ? `<span class="dsa-tag">TOP</span>` : ''}
              </div>
            `;
          }).join('')
      }
    `;
  }

  function renderPlayerBar() {
    const pb = state.data.playback || {};
    const curr = pb.currentSong;

    const thumb = document.getElementById('np-thumb');
    const title = document.getElementById('np-title');
    const artist = document.getElementById('np-artist');
    const modePill = document.getElementById('np-mode-pill');
    const likeBtn = document.getElementById('btn-np-like');

    if (curr) {
      thumb.innerHTML = coverSvg(curr.coverColor, curr.title, '100%', curr.artworkUrl);
      title.textContent = curr.title;
      artist.textContent = curr.artist;
      modePill.textContent = curr.hasAudio ? 'AUDIO' : 'SIM';
      modePill.className = `mode-pill ${curr.hasAudio ? 'audio' : 'sim'}`;
      likeBtn.classList.toggle('liked', curr.liked);
      likeBtn.innerHTML = curr.liked ? CHECK_FILLED_SVG : PLUS_CIRCLE_SVG;
      likeBtn.dataset.songId = curr.id;
      document.getElementById('time-total').textContent = formatTime(curr.durationSec);
    } else {
      thumb.innerHTML = '';
      title.textContent = 'No Track Selected';
      artist.textContent = 'Select a song to start listening';
      modePill.classList.add('hidden');
      likeBtn.classList.remove('liked');
    }

    document.getElementById('play-pause-icon').innerHTML = pb.isPlaying
      ? `<path fill="currentColor" d="M2.7 1a.7.7 0 0 0-.7.7v12.6a.7.7 0 0 0 .7.7h2.6a.7.7 0 0 0 .7-.7V1.7a.7.7 0 0 0-.7-.7H2.7zm8 0a.7.7 0 0 0-.7.7v12.6a.7.7 0 0 0 .7.7h2.6a.7.7 0 0 0 .7-.7V1.7a.7.7 0 0 0-.7-.7h-2.6z"/>`
      : `<path fill="currentColor" d="M3 1.713a.7.7 0 0 1 1.05-.607l10.89 6.288a.7.7 0 0 1 0 1.212L4.05 14.894A.7.7 0 0 1 3 14.288V1.713z"/>`;

    document.getElementById('btn-shuffle').classList.toggle('active', !!pb.shuffle);

    const repBtn = document.getElementById('btn-repeat');
    const repBadge = document.getElementById('repeat-one-badge');
    repBtn.classList.toggle('active', pb.repeatMode === 'all' || pb.repeatMode === 'one');
    repBadge.classList.toggle('hidden', pb.repeatMode !== 'one');
    repBtn.title = pb.repeatMode === 'all'
      ? 'Repeat All (Circular Linked List Active)'
      : pb.repeatMode === 'one'
        ? 'Repeat One Active'
        : 'Enable Repeat (Circular Linked List)';
  }

  // ==================== ONLINE CATALOG (ITUNES + AUDIUS, NO API KEY) ====================
  const ONLINE_PALETTE = ['#1db954', '#5038a0', '#e8115b', '#1e3264', '#006450', '#d84000', '#0d73ec', '#8d67ab'];

  function mapItunesTrack(item, idx) {
    return {
      uid: `itunes_${item.trackId}`,
      source: 'itunes',
      sourceLabel: '30s PREVIEW',
      title: item.trackName || 'Unknown Track',
      artist: item.artistName || 'Unknown Artist',
      album: item.collectionName || 'Single',
      genre: item.primaryGenreName || 'Pop',
      durationSec: item.trackTimeMillis ? Math.round(item.trackTimeMillis / 1000) : 30,
      streamUrl: item.previewUrl || '',
      artworkUrl: (item.artworkUrl100 || '').replace('100x100bb', '300x300bb'),
      coverColor: ONLINE_PALETTE[idx % ONLINE_PALETTE.length]
    };
  }

  function mapAudiusTrack(item, idx) {
    const art = item.artwork ? (item.artwork['480x480'] || item.artwork['150x150'] || '') : '';
    return {
      uid: `audius_${item.id}`,
      source: 'audius',
      sourceLabel: 'FULL STREAM',
      title: item.title || 'Unknown Track',
      artist: (item.user && item.user.name) ? item.user.name : 'Audius Artist',
      album: 'Audius Streaming',
      genre: item.genre || 'Electronic',
      durationSec: item.duration ? Math.round(item.duration) : 180,
      streamUrl: `https://api.audius.co/v1/tracks/${encodeURIComponent(item.id)}/stream?app_name=SoundSpace`,
      artworkUrl: art,
      coverColor: ONLINE_PALETTE[(idx + 3) % ONLINE_PALETTE.length]
    };
  }

  function getOnlineTrackByUid(uid) {
    const pools = [
      ...(state.onlineFeed.trending || []),
      ...(state.onlineFeed.recommended || []),
      ...(state.onlineSearch.results || [])
    ];
    return pools.find(t => t.uid === uid) || null;
  }

  async function loadOnlineFeed() {
    if (state.onlineFeed.loading || state.onlineFeed.loaded) return;
    state.onlineFeed.loading = true;
    try {
      const [audiusRes, itunesRes] = await Promise.allSettled([
        fetch('https://api.audius.co/v1/tracks/trending?app_name=SoundSpace&limit=6').then(r => r.json()),
        fetch('https://itunes.apple.com/search?term=top+hits+weeknd+coldplay&media=music&entity=song&limit=6').then(r => r.json())
      ]);

      if (audiusRes.status === 'fulfilled' && Array.isArray(audiusRes.value?.data)) {
        state.onlineFeed.trending = audiusRes.value.data.map(mapAudiusTrack);
      }
      if (itunesRes.status === 'fulfilled' && Array.isArray(itunesRes.value?.results)) {
        state.onlineFeed.recommended = itunesRes.value.results
          .filter(r => r.previewUrl)
          .map(mapItunesTrack);
      }
      state.onlineFeed.loaded = true;
    } catch (err) {
      console.warn('Online feed fetch skipped:', err);
    } finally {
      state.onlineFeed.loading = false;
      if (state.view === 'home') renderMainStage();
    }
  }

  async function searchOnlineCatalog(query) {
    const q = query.trim();
    if (!q) {
      state.onlineSearch.results = [];
      state.onlineSearch.loading = false;
      return;
    }
    state.onlineSearch.query = q;
    state.onlineSearch.loading = true;
    if (state.view === 'search') renderMainStage();

    try {
      const [itunesRes, audiusRes] = await Promise.allSettled([
        fetch(`https://itunes.apple.com/search?term=${encodeURIComponent(q)}&media=music&entity=song&limit=8`).then(r => r.json()),
        fetch(`https://api.audius.co/v1/tracks/search?query=${encodeURIComponent(q)}&app_name=SoundSpace&limit=8`).then(r => r.json())
      ]);

      // Ignore stale response if user kept typing
      if (state.searchQuery.trim() !== q) return;

      const combined = [];
      if (itunesRes.status === 'fulfilled' && Array.isArray(itunesRes.value?.results)) {
        itunesRes.value.results.filter(r => r.previewUrl).forEach((r, i) => combined.push(mapItunesTrack(r, i)));
      }
      if (audiusRes.status === 'fulfilled' && Array.isArray(audiusRes.value?.data)) {
        audiusRes.value.data.forEach((r, i) => combined.push(mapAudiusTrack(r, i)));
      }
      state.onlineSearch.results = combined;
    } catch (err) {
      console.warn('Online catalog search error:', err);
    } finally {
      if (state.searchQuery.trim() === q) {
        state.onlineSearch.loading = false;
        if (state.view === 'search') renderMainStage();
      }
    }
  }

  async function importOnlineTrack(uid, actionMode = 'save', priorityLevel = 5) {
    const track = getOnlineTrackByUid(uid);
    if (!track) return;

    const addRes = await apiPost('/api/songs', {
      title: track.title,
      artist: track.artist,
      album: track.album,
      genre: track.genre,
      durationSec: track.durationSec,
      coverColor: track.coverColor,
      streamUrl: track.streamUrl,
      artworkUrl: track.artworkUrl
    });

    const songId = addRes.song?.id;
    let latestState = addRes.state;

    if (songId && actionMode === 'play') {
      const playRes = await apiPost('/api/playback/play', { songId, playlistId: -1 });
      latestState = playRes.state;
      showToast(`Playing "${track.title}" (${track.sourceLabel})`, true);
    } else if (songId && actionMode === 'queue') {
      const qRes = await apiPost('/api/queue/regular', { songId });
      latestState = qRes.state;
      showToast(`Added "${track.title}" to FIFO Queue`, true);
    } else if (songId && actionMode === 'priority') {
      const pRes = await apiPost('/api/queue/priority', { songId, priority: priorityLevel });
      latestState = pRes.state;
      showToast(`Added "${track.title}" to Priority Max-Heap (P${priorityLevel})`, true);
    } else {
      showToast(addRes.alreadyExists ? `"${track.title}" is already in your Library` : `Saved "${track.title}" to Library & BST`, true);
    }

    if (latestState) applyState(latestState);
  }

  function buildOnlineFeedShelvesHtml() {
    const { trending, recommended, loading } = state.onlineFeed;
    if (loading && trending.length === 0 && recommended.length === 0) {
      return `
        <div class="section-header">
          <h2 class="section-title">Trending &amp; Recommended Online</h2>
          <span class="section-link">Fetching live catalog...</span>
        </div>
      `;
    }
    if (trending.length === 0 && recommended.length === 0) return '';

    const renderShelf = (title, badgeText, items) => {
      if (!items || items.length === 0) return '';
      return `
        <div class="section-header">
          <h2 class="section-title">${esc(title)} <span class="source-badge ${items[0].source}">${esc(badgeText)}</span></h2>
          <button class="section-link" data-nav="search">Search any song</button>
        </div>
        <div class="card-shelf">
          ${items.slice(0, 6).map(t => `
            <div class="media-card" data-action="online-play" data-uid="${esc(t.uid)}">
              <div class="media-card-art-wrap">
                ${coverSvg(t.coverColor, t.title, '100%', t.artworkUrl)}
                <button class="card-play-fab" data-action="online-play" data-uid="${esc(t.uid)}" title="Play ${esc(t.title)}">${PLAY_SVG}</button>
              </div>
              <div class="media-card-title">${esc(t.title)}</div>
              <div class="media-card-sub" style="display:flex;align-items:center;justify-content:space-between;gap:6px;">
                <span style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">${esc(t.artist)}</span>
                <button class="row-icon-btn" data-action="online-save" data-uid="${esc(t.uid)}" title="Save to C++ Library &amp; BST">+</button>
              </div>
            </div>
          `).join('')}
        </div>
      `;
    };

    return renderShelf('Recommended For You', 'iTunes Catalog', recommended) +
           renderShelf('Trending Full-Length', 'Audius', trending);
  }

  function buildOnlineSearchSectionHtml() {
    const { results, loading, filter } = state.onlineSearch;
    const filtered = filter === 'all' ? results : results.filter(r => r.source === filter);

    return `
      <div class="online-section-head">
        <div>
          <h2 class="section-title" style="margin-bottom:2px;">Live Online Catalog (iTunes + Audius)</h2>
          <p style="font-size:12.5px;color:var(--text-secondary);">Play any track immediately or save it into your C++ Library, BST, Playlists &amp; Queues.</p>
        </div>
        <div style="display:flex;gap:6px;">
          <button class="chip ${filter === 'all' ? 'active' : ''}" data-online-filter="all">All (${results.length})</button>
          <button class="chip ${filter === 'itunes' ? 'active' : ''}" data-online-filter="itunes">iTunes (30s Preview)</button>
          <button class="chip ${filter === 'audius' ? 'active' : ''}" data-online-filter="audius">Audius (Full)</button>
        </div>
      </div>

      ${loading ? `<div style="padding:24px;text-align:center;color:var(--text-secondary);">Searching iTunes &amp; Audius catalogs...</div>` : (
        filtered.length === 0 ? `<div style="padding:24px;color:var(--text-secondary);">No online results for "${esc(state.searchQuery)}".</div>` : `
          <div class="track-table-head">
            <div style="text-align:center">#</div>
            <div>Title</div>
            <div class="col-album">Album</div>
            <div class="col-genre">Source</div>
            <div style="text-align:right">Actions</div>
            <div style="text-align:right">&#9201;</div>
          </div>
          <div class="track-table-body">
            ${filtered.map((t, idx) => `
              <div class="track-row" data-uid="${esc(t.uid)}">
                <div class="col-idx">
                  <span class="idx-num">${idx + 1}</span>
                  <button class="idx-play-btn" data-action="online-play" data-uid="${esc(t.uid)}" title="Play">${PLAY_SVG}</button>
                </div>
                <div class="col-title">
                  <div class="track-art-sm">${coverSvg(t.coverColor, t.title, '100%', t.artworkUrl)}</div>
                  <div class="track-text">
                    <div class="track-name">${esc(t.title)}</div>
                    <div class="track-artist">${esc(t.artist)}</div>
                  </div>
                </div>
                <div class="col-album">${esc(t.album)}</div>
                <div class="col-genre"><span class="source-badge ${t.source}">${t.source === 'audius' ? 'FULL' : '30s'}</span></div>
                <div class="col-actions">
                  <button class="row-icon-btn" data-action="online-save" data-uid="${esc(t.uid)}" title="Save to C++ Library &amp; BST">+</button>
                  <button class="row-icon-btn" data-action="online-queue" data-uid="${esc(t.uid)}" title="Import &amp; Add to FIFO Queue">+Q</button>
                  <button class="row-icon-btn priority-btn" data-action="online-priority" data-uid="${esc(t.uid)}" title="Import &amp; Push to Priority Heap">&#9733;</button>
                </div>
                <div class="col-dur">${formatTime(t.durationSec)}</div>
              </div>
            `).join('')}
          </div>
        `
      )}
    `;
  }

  // ==================== ACTIONS ====================
  async function runSort(silent = false) {
    try {
      const res = await api(`/api/library/sort?field=${encodeURIComponent(state.sortField)}&algo=${encodeURIComponent(state.sortAlgo)}&order=${encodeURIComponent(state.sortOrder)}`);
      state.sortedSongs = res.songs;
      state.lastSortStats = res;
      renderMainStage();
      if (!silent) {
        showToast(`Sorted by ${res.field} via ${res.algorithm} (${res.elapsedUs} µs)`, true);
      }
    } catch (err) {
      if (!silent) showToast('Sort failed: ' + err.message);
    }
  }

  async function runSearch() {
    const q = state.searchQuery.trim();
    if (!q) {
      state.searchResults = null;
      state.lastSearchStats = null;
      state.onlineSearch.results = [];
      state.onlineSearch.loading = false;
      if (state.view === 'search') renderMainStage();
      return;
    }
    try {
      const field = state.searchMode === 'bst' ? 'title' : state.searchField;
      const res = await api(`/api/library/search?q=${encodeURIComponent(q)}&field=${encodeURIComponent(field)}&mode=${encodeURIComponent(state.searchMode)}`);
      state.searchResults = res.songs;
      state.lastSearchStats = res;
      if (state.view !== 'search') {
        navigateTo('search');
      } else {
        renderMainStage();
      }
      searchOnlineCatalog(q);
    } catch (err) {
      console.error(err);
    }
  }

  function closeContextPopover() {
    document.getElementById('context-popover').classList.add('hidden');
  }

  function openContextPopover(anchorBtn, html) {
    const pop = document.getElementById('context-popover');
    pop.innerHTML = html;
    pop.classList.remove('hidden');
    const rect = anchorBtn.getBoundingClientRect();
    const popW = pop.offsetWidth || 220;
    const popH = pop.offsetHeight || 200;
    let left = rect.right - popW;
    let top = rect.bottom + 6;
    if (left < 12) left = 12;
    if (top + popH > window.innerHeight - 90) top = rect.top - popH - 6;
    pop.style.left = `${left}px`;
    pop.style.top = `${Math.max(12, top)}px`;
  }

  // ==================== GLOBAL EVENT DELEGATION ====================
  document.addEventListener('click', async (e) => {
    const target = e.target;

    // Close dropdowns / popovers when clicking outside
    if (!target.closest('.profile-wrap')) {
      document.getElementById('profile-dropdown').classList.add('hidden');
    }
    if (!target.closest('#context-popover') && !target.closest('[data-action="open-song-menu"]') && !target.closest('[data-action="open-priority-menu"]')) {
      closeContextPopover();
    }

    // Modal close buttons
    const closeBtn = target.closest('.modal-close');
    if (closeBtn) {
      document.getElementById(closeBtn.dataset.close).classList.add('hidden');
      return;
    }

    // Direct action buttons (stop propagation so card click doesn't also navigate)
    const actionBtn = target.closest('[data-action]');
    if (actionBtn) {
      e.stopPropagation();
      const act = actionBtn.dataset.action;
      const songId = Number(actionBtn.dataset.songId);
      const plId = Number(actionBtn.dataset.plId);
      const idx = Number(actionBtn.dataset.idx);

      try {
        if (act === 'online-play' && actionBtn.dataset.uid) {
          await importOnlineTrack(actionBtn.dataset.uid, 'play');
          return;
        }
        if (act === 'online-save' && actionBtn.dataset.uid) {
          await importOnlineTrack(actionBtn.dataset.uid, 'save');
          return;
        }
        if (act === 'online-queue' && actionBtn.dataset.uid) {
          await importOnlineTrack(actionBtn.dataset.uid, 'queue');
          return;
        }
        if (act === 'online-priority' && actionBtn.dataset.uid) {
          await importOnlineTrack(actionBtn.dataset.uid, 'priority', 5);
          return;
        }
        if (act === 'play-track' && songId) {
          const isSame = state.data.playback?.currentSongId === songId;
          if (isSame && !actionBtn.classList.contains('media-card')) {
            const res = await apiPost('/api/playback/toggle', {});
            applyState(res.state);
          } else {
            const res = await apiPost('/api/playback/play', { songId, playlistId: Number.isNaN(plId) ? -1 : plId });
            applyState(res.state);
          }
          return;
        }
        if (act === 'play-playlist' && plId) {
          const res = await apiPost('/api/playback/play', { playlistId: plId, startIndex: 0 });
          applyState(res.state);
          return;
        }
        if (act === 'toggle-like' && songId) {
          const res = await apiPost(`/api/songs/${songId}/like`, {});
          applyState(res.state);
          return;
        }
        if (act === 'enqueue-reg' && songId) {
          const res = await apiPost('/api/queue/regular', { songId });
          applyState(res.state);
          showToast('Added to Queue (FIFO)', true);
          return;
        }
        if (act === 'open-priority-menu' && songId) {
          openContextPopover(actionBtn, `
            <div class="popover-label">Push to Priority Max-Heap</div>
            ${[5, 4, 3, 2, 1].map(p => `
              <button class="popover-item" data-action="enqueue-prio" data-song-id="${songId}" data-prio="${p}">
                <span>Priority Level ${p} ${p === 5 ? '(Highest)' : p === 1 ? '(Lowest)' : ''}</span>
                <span class="prio-tag">P${p}</span>
              </button>
            `).join('')}
          `);
          return;
        }
        if (act === 'enqueue-prio' && songId) {
          const prio = Number(actionBtn.dataset.prio) || 5;
          closeContextPopover();
          const res = await apiPost('/api/queue/priority', { songId, priority: prio });
          applyState(res.state);
          showToast(`Added to Priority Max-Heap (P${prio})`, true);
          return;
        }
        if (act === 'open-song-menu' && songId) {
          const playlists = state.data.playlists || [];
          const allowRemove = actionBtn.dataset.allowRemove === '1';
          const allowDelete = actionBtn.dataset.allowDelete === '1';
          openContextPopover(actionBtn, `
            <div class="popover-label">Add to Playlist (DLL)</div>
            ${playlists.map(pl => `
              <button class="popover-item" data-action="add-song-pl" data-song-id="${songId}" data-pl-id="${pl.id}">
                <span>${esc(pl.name)}</span>
                <span style="color:var(--text-secondary);font-size:11px;">+</span>
              </button>
            `).join('')}
            <div class="dropdown-sep"></div>
            <button class="popover-item" data-action="enqueue-reg" data-song-id="${songId}">Add to FIFO Queue</button>
            ${allowRemove ? `<button class="popover-item" style="color:#ff7b7b;" data-action="pl-remove-song" data-pl-id="${plId}" data-idx="${idx}">Remove from Playlist</button>` : ''}
            ${allowDelete ? `<button class="popover-item" style="color:#ff7b7b;" data-action="delete-song" data-song-id="${songId}">Delete from Library</button>` : ''}
          `);
          return;
        }
        if (act === 'add-song-pl' && songId && plId) {
          closeContextPopover();
          const res = await apiPost(`/api/playlists/${plId}/songs`, { songId });
          applyState(res.state);
          showToast('Added track to Playlist (Doubly LL)', true);
          return;
        }
        if (act === 'pl-remove-song' && plId) {
          closeContextPopover();
          const res = await api(`/api/playlists/${plId}/songs/${idx}`, { method: 'DELETE' });
          applyState(res.state);
          showToast('Removed track (Undo available)');
          return;
        }
        if (act === 'pl-move-up' && plId && idx > 0) {
          const res = await apiPost(`/api/playlists/${plId}/reorder`, { fromIndex: idx, toIndex: idx - 1 });
          applyState(res.state);
          return;
        }
        if (act === 'pl-move-down' && plId) {
          const res = await apiPost(`/api/playlists/${plId}/reorder`, { fromIndex: idx, toIndex: idx + 1 });
          applyState(res.state);
          return;
        }
        if (act === 'delete-song' && songId) {
          closeContextPopover();
          const res = await api(`/api/songs/${songId}`, { method: 'DELETE' });
          applyState(res.state);
          showToast('Deleted song from library & BST');
          return;
        }
        if (act === 'remove-prio') {
          const heapIdx = Number(actionBtn.dataset.heapIdx);
          const res = await api(`/api/queue/priority/${heapIdx}`, { method: 'DELETE' });
          applyState(res.state);
          showToast('Removed from Priority Heap (Undo available)');
          return;
        }
        if (act === 'q-up' && idx > 0) {
          const res = await apiPost('/api/queue/regular/reorder', { fromIndex: idx, toIndex: idx - 1 });
          applyState(res.state);
          return;
        }
        if (act === 'q-down') {
          const res = await apiPost('/api/queue/regular/reorder', { fromIndex: idx, toIndex: idx + 1 });
          applyState(res.state);
          return;
        }
        if (act === 'q-remove') {
          const res = await api(`/api/queue/regular/${idx}`, { method: 'DELETE' });
          applyState(res.state);
          showToast('Removed from Queue (Undo available)');
          return;
        }
      } catch (err) {
        showToast('Action failed: ' + err.message);
      }
      return;
    }

    // Navigation clicks
    const navEl = target.closest('[data-nav]');
    if (navEl) {
      const dest = navEl.dataset.nav;
      const plId = navEl.dataset.plId ? Number(navEl.dataset.plId) : null;
      navigateTo(dest, plId);
      return;
    }

    // Home filter pills
    const homeChip = target.closest('[data-home-filter]');
    if (homeChip) {
      state.homeFilter = homeChip.dataset.homeFilter;
      renderMainStage();
      return;
    }

    // Online search source filter pills
    const onlineChip = target.closest('[data-online-filter]');
    if (onlineChip) {
      state.onlineSearch.filter = onlineChip.dataset.onlineFilter;
      renderMainStage();
      return;
    }

    // Browse genre cards
    const genreCard = target.closest('[data-browse-genre]');
    if (genreCard) {
      const genre = genreCard.dataset.browseGenre;
      state.searchQuery = genre;
      state.searchField = 'genre';
      document.getElementById('global-search-input').value = genre;
      document.getElementById('btn-search-clear').classList.remove('hidden');
      runSearch();
      return;
    }

    // Dynamic view buttons
    if (target.id === 'btn-open-add-song') {
      document.getElementById('modal-add-song').classList.remove('hidden');
    } else if (target.id === 'btn-home-create-pl') {
      document.getElementById('modal-create-playlist').classList.remove('hidden');
    } else if (target.id === 'btn-run-sort') {
      runSort();
    } else if (target.id === 'btn-add-selected-to-pl') {
      const plId = Number(target.dataset.plId);
      const sel = document.getElementById('select-add-to-pl');
      if (sel && sel.value) {
        const res = await apiPost(`/api/playlists/${plId}/songs`, { songId: Number(sel.value) });
        applyState(res.state);
        showToast('Inserted track into Doubly Linked List', true);
      }
    } else if (target.id === 'btn-pl-undo') {
      triggerUndo();
    } else if (target.id === 'btn-delete-pl') {
      const plId = Number(target.dataset.plId);
      const res = await api(`/api/playlists/${plId}`, { method: 'DELETE' });
      applyState(res.state);
      navigateTo('home');
      showToast('Playlist deleted');
    } else if (target.id === 'btn-np-open-queue') {
      state.rightTab = 'queue';
      renderRightPanel();
    } else if (target.id === 'btn-clear-prio') {
      const res = await apiPost('/api/queue/priority/clear', {});
      applyState(res.state);
      showToast('Cleared Priority Max-Heap');
    } else if (target.id === 'btn-clear-reg') {
      const res = await apiPost('/api/queue/regular/clear', {});
      applyState(res.state);
      showToast('Cleared FIFO Queue');
    } else if (target.id === 'btn-refresh-dsa') {
      loadDsaInspect();
      showToast('Refreshed live C++ DSA snapshot', true);
    } else if (target.id === 'btn-run-benchmarks') {
      runBenchmarks();
    } else if (target.id === 'btn-export-csv' && state.benchData?.csv) {
      const blob = new Blob([state.benchData.csv], { type: 'text/csv;charset=utf-8;' });
      const a = document.createElement('a');
      a.href = URL.createObjectURL(blob);
      a.download = 'soundspace_dsa_benchmarks.csv';
      a.click();
      showToast('Downloaded soundspace_dsa_benchmarks.csv', true);
    }
  });

  // Dynamic select changes
  document.addEventListener('change', (e) => {
    const id = e.target.id;
    if (id === 'select-sort-field') {
      state.sortField = e.target.value;
      runSort();
    } else if (id === 'select-sort-algo') {
      state.sortAlgo = e.target.value;
      if (state.sortAlgo === 'bst') state.sortField = 'title';
      runSort();
    } else if (id === 'select-sort-order') {
      state.sortOrder = e.target.value;
      runSort();
    } else if (id === 'select-search-mode') {
      state.searchMode = e.target.value;
      if (state.searchMode !== 'linear' && state.searchField === 'all') {
        state.searchField = 'title';
      }
      if (state.searchQuery.trim()) runSearch();
      else renderMainStage();
    } else if (id === 'select-search-field') {
      state.searchField = e.target.value;
      if (state.searchQuery.trim()) runSearch();
    }
  });

  async function triggerUndo() {
    try {
      const res = await apiPost('/api/undo', {});
      if (res.ok) {
        applyState(res.state);
        showToast(`Undone: ${res.undone}`, true);
      } else {
        showToast('Undo Stack is empty');
      }
    } catch (err) {
      showToast('Undo failed: ' + err.message);
    }
  }

  // ==================== STATIC CHROME BINDINGS ====================
  function bindStaticControls() {
    document.getElementById('btn-brand-home').addEventListener('click', () => navigateTo('home'));
    document.getElementById('btn-home').addEventListener('click', () => navigateTo('home'));
    document.getElementById('btn-library-view').addEventListener('click', () => navigateTo('library'));
    document.getElementById('btn-open-search').addEventListener('click', () => {
      navigateTo('search');
      document.getElementById('global-search-input').focus();
    });

    document.getElementById('btn-nav-back').addEventListener('click', () => {
      if (state.navIndex > 0) {
        state.navIndex--;
        const entry = state.navHistory[state.navIndex];
        navigateTo(entry.view, entry.playlistId, false);
      }
    });
    document.getElementById('btn-nav-forward').addEventListener('click', () => {
      if (state.navIndex < state.navHistory.length - 1) {
        state.navIndex++;
        const entry = state.navHistory[state.navIndex];
        navigateTo(entry.view, entry.playlistId, false);
      }
    });

    // Global Search input
    const searchInput = document.getElementById('global-search-input');
    const clearBtn = document.getElementById('btn-search-clear');
    let searchDebounce = null;
    searchInput.addEventListener('focus', () => {
      if (state.view !== 'search') navigateTo('search');
    });
    searchInput.addEventListener('input', () => {
      state.searchQuery = searchInput.value;
      clearBtn.classList.toggle('hidden', !state.searchQuery);
      clearTimeout(searchDebounce);
      searchDebounce = setTimeout(runSearch, 140);
    });
    clearBtn.addEventListener('click', () => {
      searchInput.value = '';
      state.searchQuery = '';
      clearBtn.classList.add('hidden');
      runSearch();
    });

    // Top bar actions
    document.getElementById('btn-undo-top').addEventListener('click', triggerUndo);
    document.getElementById('btn-add-song-top').addEventListener('click', () => {
      document.getElementById('modal-add-song').classList.remove('hidden');
    });
    document.getElementById('btn-create-playlist').addEventListener('click', () => {
      document.getElementById('modal-create-playlist').classList.remove('hidden');
    });

    // Profile menu
    document.getElementById('btn-profile-menu').addEventListener('click', () => {
      document.getElementById('profile-dropdown').classList.toggle('hidden');
    });
    document.getElementById('menu-open-dsa').addEventListener('click', () => {
      document.getElementById('profile-dropdown').classList.add('hidden');
      navigateTo('dsa');
    });
    document.getElementById('menu-open-bench').addEventListener('click', () => {
      document.getElementById('profile-dropdown').classList.add('hidden');
      navigateTo('benchmarks');
    });
    document.getElementById('menu-save-disk').addEventListener('click', async () => {
      document.getElementById('profile-dropdown').classList.add('hidden');
      await apiPost('/api/persistence/save', {});
      showToast('Saved library, playlists & queue to disk', true);
    });
    document.getElementById('menu-reload-disk').addEventListener('click', async () => {
      document.getElementById('profile-dropdown').classList.add('hidden');
      const res = await apiPost('/api/persistence/reload', {});
      applyState(res.state);
      showToast('Reloaded state from data/ files', true);
    });
    document.getElementById('menu-reset-demo').addEventListener('click', async () => {
      document.getElementById('profile-dropdown').classList.add('hidden');
      const res = await apiPost('/api/persistence/reset', {});
      applyState(res.state);
      navigateTo('home');
      showToast('Reset to starter library & playlists', true);
    });

    // Sidebar filter chips
    document.getElementById('sidebar-chips').addEventListener('click', (e) => {
      const chip = e.target.closest('.chip');
      if (!chip) return;
      state.sidebarFilter = chip.dataset.filter;
      document.querySelectorAll('#sidebar-chips .chip').forEach(c => c.classList.toggle('active', c === chip));
      renderSidebar();
    });

    // Right panel tabs & toggles
    document.querySelectorAll('.right-tab').forEach(tab => {
      tab.addEventListener('click', () => {
        state.rightTab = tab.dataset.rtab;
        renderRightPanel();
      });
    });
    document.getElementById('btn-close-right').addEventListener('click', () => {
      state.rightOpen = false;
      renderRightPanel();
    });
    document.getElementById('btn-toggle-np').addEventListener('click', () => {
      if (state.rightOpen && state.rightTab === 'now-playing') {
        state.rightOpen = false;
      } else {
        state.rightOpen = true;
        state.rightTab = 'now-playing';
      }
      renderRightPanel();
    });
    document.getElementById('btn-toggle-queue').addEventListener('click', () => {
      if (state.rightOpen && state.rightTab === 'queue') {
        state.rightOpen = false;
      } else {
        state.rightOpen = true;
        state.rightTab = 'queue';
      }
      renderRightPanel();
    });
    document.getElementById('btn-open-dsa-bar').addEventListener('click', () => navigateTo('dsa'));
    document.getElementById('btn-open-bench-bar').addEventListener('click', () => navigateTo('benchmarks'));

    // Player Bar Transport
    document.getElementById('btn-play-pause').addEventListener('click', async () => {
      const res = await apiPost('/api/playback/toggle', {});
      applyState(res.state);
    });
    document.getElementById('btn-next').addEventListener('click', async () => {
      const res = await apiPost('/api/playback/next', { autoEnded: false });
      applyState(res.state);
    });
    document.getElementById('btn-prev').addEventListener('click', async () => {
      const res = await apiPost('/api/playback/prev', {});
      applyState(res.state);
    });
    document.getElementById('btn-shuffle').addEventListener('click', async () => {
      const res = await apiPost('/api/playback/shuffle', {});
      applyState(res.state);
      showToast(res.state.playback.shuffle ? 'Shuffle On' : 'Shuffle Off');
    });
    document.getElementById('btn-repeat').addEventListener('click', async () => {
      const res = await apiPost('/api/playback/repeat', {});
      applyState(res.state);
      const rm = res.state.playback.repeatMode;
      showToast(rm === 'all' ? 'Repeat All (Circular Linked List)' : rm === 'one' ? 'Repeat One' : 'Repeat Off');
    });
    document.getElementById('btn-np-like').addEventListener('click', async (e) => {
      const id = Number(e.currentTarget.dataset.songId);
      if (!id) return;
      const res = await apiPost(`/api/songs/${id}/like`, {});
      applyState(res.state);
    });

    // Progress slider seeking (both Real Audio & Simulated Playback!)
    const progSlider = document.getElementById('progress-slider');
    progSlider.addEventListener('input', () => {
      state.isSeeking = true;
      const pct = Number(progSlider.value);
      document.getElementById('progress-fill').style.width = `${pct}%`;
      const song = state.data?.playback?.currentSong;
      if (song) {
        const total = (song.hasAudio && Number.isFinite(audioEl.duration) && audioEl.duration > 0) ? audioEl.duration : song.durationSec;
        document.getElementById('time-current').textContent = formatTime((pct / 100) * total);
      }
    });
    progSlider.addEventListener('change', () => {
      const pct = Number(progSlider.value);
      const song = state.data?.playback?.currentSong;
      if (song) {
        if (song.hasAudio && Number.isFinite(audioEl.duration) && audioEl.duration > 0) {
          audioEl.currentTime = (pct / 100) * audioEl.duration;
        } else {
          state.simElapsed = (pct / 100) * song.durationSec;
        }
      }
      state.isSeeking = false;
    });

    // Volume slider & mute
    const volSlider = document.getElementById('volume-slider');
    const volFill = document.getElementById('volume-fill');
    volSlider.addEventListener('input', () => {
      state.volume = Number(volSlider.value);
      state.muted = state.volume === 0;
      audioEl.volume = state.volume;
      volFill.style.width = `${state.volume * 100}%`;
    });
    document.getElementById('btn-mute').addEventListener('click', () => {
      state.muted = !state.muted;
      audioEl.volume = state.muted ? 0 : state.volume;
      volFill.style.width = state.muted ? '0%' : `${state.volume * 100}%`;
      volSlider.value = state.muted ? 0 : state.volume;
    });

    // Auto-detect duration when attaching a local audio file in Add Song Modal
    const fileInput = document.getElementById('input-audio-file');
    fileInput.addEventListener('change', () => {
      const f = fileInput.files && fileInput.files[0];
      const hint = document.getElementById('audio-upload-hint');
      if (!f) {
        hint.textContent = 'If omitted, SoundSpace seamlessly plays with the built-in simulated playback timer.';
        return;
      }
      hint.textContent = `Selected: ${f.name} (${(f.size / 1024).toFixed(0)} KB) — real local audio playback enabled!`;
      const probe = document.createElement('audio');
      probe.preload = 'metadata';
      probe.src = URL.createObjectURL(f);
      probe.onloadedmetadata = () => {
        if (Number.isFinite(probe.duration) && probe.duration > 0) {
          document.getElementById('input-song-duration').value = Math.round(probe.duration);
        }
        URL.revokeObjectURL(probe.src);
      };
    });

    // Add Song Form Submit
    document.getElementById('form-add-song').addEventListener('submit', async (e) => {
      e.preventDefault();
      const form = e.target;
      const submitBtn = document.getElementById('btn-submit-song');
      submitBtn.disabled = true;
      submitBtn.textContent = 'Saving...';

      try {
        let uploadedAudioFile = '';
        const f = fileInput.files && fileInput.files[0];
        if (f) {
          const uploadRes = await fetch(`/api/upload-audio?filename=${encodeURIComponent(f.name)}`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/octet-stream' },
            body: f
          });
          if (!uploadRes.ok) throw new Error('Audio upload failed');
          const upJson = await uploadRes.json();
          uploadedAudioFile = upJson.audioFile;
        }

        const payload = {
          title: form.title.value.trim(),
          artist: form.artist.value.trim(),
          album: form.album.value.trim() || 'Single',
          genre: form.genre.value,
          durationSec: Number(form.durationSec.value) || 180,
          coverColor: form.coverColor.value,
          audioFile: uploadedAudioFile
        };

        const res = await apiPost('/api/songs', payload);
        applyState(res.state);
        form.reset();
        fileInput.value = '';
        document.getElementById('modal-add-song').classList.add('hidden');
        showToast(`Added "${payload.title}" to Library & BST`, true);
      } catch (err) {
        showToast('Failed to add song: ' + err.message);
      } finally {
        submitBtn.disabled = false;
        submitBtn.textContent = 'Add to Library';
      }
    });

    // Create Playlist Color Swatches & Submit
    document.getElementById('playlist-color-swatches').addEventListener('click', (e) => {
      const sw = e.target.closest('.swatch');
      if (!sw) return;
      document.querySelectorAll('#playlist-color-swatches .swatch').forEach(s => s.classList.remove('active'));
      sw.classList.add('active');
      document.getElementById('input-playlist-color').value = sw.dataset.color;
    });

    document.getElementById('form-create-playlist').addEventListener('submit', async (e) => {
      e.preventDefault();
      const form = e.target;
      try {
        const res = await apiPost('/api/playlists', {
          name: form.name.value.trim(),
          description: form.description.value.trim(),
          accentColor: form.accentColor.value
        });
        applyState(res.state);
        form.reset();
        document.getElementById('modal-create-playlist').classList.add('hidden');
        if (res.playlist) {
          navigateTo('playlist', res.playlist.id);
        }
        showToast(`Created playlist "${res.playlist.name}" (Doubly LL)`, true);
      } catch (err) {
        showToast('Failed to create playlist: ' + err.message);
      }
    });

    // Keyboard shortcuts (Space = play/pause when not typing in input)
    document.addEventListener('keydown', (e) => {
      if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT' || e.target.tagName === 'TEXTAREA') return;
      if (e.code === 'Space') {
        e.preventDefault();
        document.getElementById('btn-play-pause').click();
      } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'z') {
        e.preventDefault();
        triggerUndo();
      }
    });
  }

  // ==================== BOOTSTRAP ====================
  bindStaticControls();
  fetchFullState().then(() => {
    loadOnlineFeed();
  }).catch(err => {
    console.error('Failed to initialize SoundSpace:', err);
    showToast('Could not connect to SoundSpace C++ server');
  });
})();
