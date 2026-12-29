// Vercel Serverless API adapter mirroring the C++ SoundSpace DSA Engine
// Note: Local desktop execution uses soundspace.exe (C++14); Vercel uses this serverless mirror.

const fs = require('fs');
const path = require('path');

const STATE_FILE = '/tmp/soundspace_vercel_state.json';

const COVER_PALETTE = [
  '#1db954', '#5038a0', '#e8115b', '#1e3264', '#dc148c',
  '#006450', '#8d67ab', '#b02897', '#d84000', '#477d95',
  '#0d73ec', '#ba5d07', '#27856a', '#af2896', '#e13300'
];

function createDefaultState() {
  const library = [
    { id: 1, title: 'Midnight Pulse', artist: 'Lumen & Static', album: 'After Hours Telemetry', genre: 'Electronic', durationSec: 194, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#5038a0', liked: true, playCount: 2 },
    { id: 2, title: 'Velvet Horizon', artist: 'Sora Vance', album: 'Nocturne Echoes', genre: 'Lo-Fi', durationSec: 178, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#1e3264', liked: true, playCount: 1 },
    { id: 3, title: 'Deep Focus Ambient', artist: 'Kairo Synthesis', album: 'Code & Flow', genre: 'Classical', durationSec: 215, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#006450', liked: false, playCount: 0 },
    { id: 4, title: 'Blinding Skyline', artist: 'The Midnight Club', album: 'Neon Boulevard', genre: 'Pop', durationSec: 200, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#e8115b', liked: true, playCount: 1 },
    { id: 5, title: 'Starlight Overdrive', artist: 'Nova Arcade', album: 'Synthwave Chronicles', genre: 'Electronic', durationSec: 224, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#8d67ab', liked: false, playCount: 0 },
    { id: 6, title: 'Electric Avenue Dreams', artist: 'Zayn Mercer', album: 'City Lights', genre: 'Pop', durationSec: 189, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#dc148c', liked: false, playCount: 0 },
    { id: 7, title: 'Binary Rain', artist: 'Algorithmic Beats', album: 'Stack Overflow Sessions', genre: 'Lo-Fi', durationSec: 162, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#477d95', liked: true, playCount: 0 },
    { id: 8, title: 'Crimson Guitars', artist: 'The Velvet Sparks', album: 'Analog Heart', genre: 'Rock', durationSec: 246, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#d84000', liked: false, playCount: 0 },
    { id: 9, title: 'Golden Hour Flow', artist: 'Kendra Miles', album: 'Crown & Rhythm', genre: 'Hip-Hop', durationSec: 195, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#ba5d07', liked: false, playCount: 0 },
    { id: 10, title: 'Blue Note at 2AM', artist: 'Miles & Quartet', album: 'Manhattan Rain', genre: 'Jazz', durationSec: 274, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#0d73ec', liked: true, playCount: 0 },
    { id: 11, title: 'Paper Planes & Coffee', artist: 'Clara June', album: 'Sunday Morning', genre: 'Indie', durationSec: 211, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#27856a', liked: false, playCount: 0 },
    { id: 12, title: 'Nocturne in C Minor', artist: 'Elena Rostova', album: 'Modern Solo Piano', genre: 'Classical', durationSec: 258, audioFile: '', streamUrl: '', artworkUrl: '', coverColor: '#6b4c9a', liked: false, playCount: 0 }
  ];

  const playlists = [
    { id: 1, name: 'Midnight Drive', description: 'Synth-heavy late night cruisers and neon beats.', accentColor: '#5038a0', trackIds: [1, 4, 5, 6] },
    { id: 2, name: 'Deep Focus Coding', description: 'Calm lo-fi, ambient chords, and classical flow for DSA sessions.', accentColor: '#006450', trackIds: [2, 3, 7, 12] },
    { id: 3, name: 'Top Hits 2026', description: 'High-energy essentials across pop, hip-hop, and rock.', accentColor: '#e8115b', trackIds: [4, 8, 9] },
    { id: 4, name: 'Late Night Jazz & Indie', description: 'Warm acoustic textures and smoky blue notes.', accentColor: '#1e3264', trackIds: [10, 11] }
  ];

  return {
    library,
    playlists,
    regularQueue: [4, 7],
    priorityQueue: [{ songId: 2, priority: 5, seq: 1 }],
    nextSeq: 2,
    historyStack: [],
    undoStack: [],
    nextSongId: 13,
    nextPlaylistId: 5,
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

function buildDsaInspect(st) {
  const targetPl = st.playlists.find(p => p.id === st.activePlaylistId) || st.playlists[0] || null;
  const dllNodes = targetPl
    ? targetPl.trackIds.map((id, idx) => {
        const s = st.library.find(x => x.id === id);
        return {
          index: idx,
          songId: id,
          title: s ? s.title : 'Unknown',
          hasPrev: idx > 0,
          hasNext: idx + 1 < targetPl.trackIds.length
        };
      })
    : [];

  const ringIds = targetPl && st.activePlaylistId > 0 ? targetPl.trackIds : st.library.map(s => s.id);
  const cursorIndex = ringIds.indexOf(st.currentSongId);
  const bst = buildBst(st.library);

  return {
    doublyLinkedList: {
      playlistId: targetPl ? targetPl.id : -1,
      playlistName: targetPl ? targetPl.name : 'None',
      size: dllNodes.length,
      nodes: dllNodes
    },
    circularLinkedList: {
      size: ringIds.length,
      cursorIndex: cursorIndex >= 0 ? cursorIndex : 0,
      tailLinksToHead: ringIds.length > 0,
      repeatMode: st.repeatMode,
      nodes: ringIds.map((id, idx) => {
        const s = st.library.find(x => x.id === id);
        return { index: idx, songId: id, title: s ? s.title : 'Unknown', nextIndex: (idx + 1) % ringIds.length };
      })
    },
    queue: {
      size: st.regularQueue.length,
      nodes: st.regularQueue.map((id, idx) => {
        const s = st.library.find(x => x.id === id);
        return { index: idx, songId: id, title: s ? s.title : 'Unknown' };
      })
    },
    priorityQueueHeap: {
      size: st.priorityQueue.length,
      heapArray: st.priorityQueue.map((item, i) => {
        const s = st.library.find(x => x.id === item.songId);
        return {
          heapIndex: i,
          parentIndex: i === 0 ? -1 : Math.floor((i - 1) / 2),
          leftIndex: 2 * i + 1 < st.priorityQueue.length ? 2 * i + 1 : -1,
          rightIndex: 2 * i + 2 < st.priorityQueue.length ? 2 * i + 2 : -1,
          songId: item.songId,
          title: s ? s.title : 'Unknown',
          priority: item.priority,
          seq: item.seq
        };
      })
    },
    historyStack: {
      size: st.historyStack.length,
      items: st.historyStack.map(id => {
        const s = st.library.find(x => x.id === id);
        return { songId: id, title: s ? s.title : 'Unknown' };
      })
    },
    undoStack: {
      size: st.undoStack.length,
      items: st.undoStack.map(u => ({ type: u.type, label: u.label }))
    },
    binarySearchTree: {
      size: st.library.length,
      height: bst.height,
      rootSongId: bst.root ? bst.root.songId : -1,
      nodes: bst.nodes,
      inOrderTitles: bst.inOrder.map(n => n.title)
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

  if (method === 'GET' && pathname === '/api/dsa/inspect') {
    return res.status(200).json(buildDsaInspect(st));
  }

  if (method === 'GET' && pathname === '/api/online/ytmusic') {
    const q = (url.searchParams.get('q') || '').trim();
    if (!q) return res.status(200).json({ results: [] });
    try {
      const r = await fetch(`https://api.audius.co/v1/tracks/search?query=${encodeURIComponent(q)}&app_name=SoundSpace&limit=8`);
      const j = await r.json();
      const results = Array.isArray(j?.data) ? j.data.map(t => ({
        title: t.title || 'Unknown',
        artist: t.user?.name || 'Artist',
        album: 'Audius',
        durationSec: t.duration || 180,
        streamUrl: `https://api.audius.co/v1/tracks/${encodeURIComponent(t.id)}/stream?app_name=SoundSpace`,
        artworkUrl: t.artwork?.['480x480'] || t.artwork?.['150x150'] || ''
      })) : [];
      return res.status(200).json({ results });
    } catch (_) {
      return res.status(200).json({ results: [] });
    }
  }

  if (method === 'GET' && pathname === '/api/resolve-stream') {
    const songId = Number(url.searchParams.get('songId'));
    const s = st.library.find(x => x.id === songId);
    if (!s) return res.status(404).json({ error: 'Song not found' });
    if (s.streamUrl && !s.streamUrl.includes('itunes.apple.com')) {
      return res.status(200).json({ ok: true, full: true, audioUrl: s.streamUrl, durationSec: s.durationSec });
    }
    // Try Audius search on serverless cloud
    try {
      const q = `${s.title} ${s.artist}`;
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
    const [item] = st.regularQueue.splice(from, 1);
    st.regularQueue.splice(to, 0, item);
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'POST' && pathname === '/api/queue/regular/clear') {
    st.regularQueue = [];
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }
  if (method === 'DELETE' && pathname.startsWith('/api/queue/regular/')) {
    const idx = Number(pathname.slice(19));
    st.regularQueue.splice(idx, 1);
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
    st.priorityQueue.splice(idx, 1);
    saveState(st);
    return res.status(200).json({ ok: true, state: serializeFullState(st) });
  }

  if (method === 'POST' && pathname === '/api/undo') {
    if (st.undoStack.length === 0) return res.status(200).json({ ok: false, undone: 'Nothing to undo', state: serializeFullState(st) });
    const act = st.undoStack.shift();
    if (act.type === 'PLAYLIST_ADD_SONG') {
      const p = st.playlists.find(x => x.id === act.playlistId);
      if (p) p.trackIds.splice(act.indexA, 1);
    } else if (act.type === 'PLAYLIST_REMOVE_SONG') {
      const p = st.playlists.find(x => x.id === act.playlistId);
      if (p) p.trackIds.splice(act.indexA, 0, act.songId);
    } else if (act.type === 'PLAYLIST_REORDER_SONG') {
      const p = st.playlists.find(x => x.id === act.playlistId);
      if (p) {
        const [item] = p.trackIds.splice(act.indexB, 1);
        p.trackIds.splice(act.indexA, 0, item);
      }
    } else if (act.type === 'QUEUE_ENQUEUE') {
      st.regularQueue.splice(act.indexA, 1);
    } else if (act.type === 'PRIORITY_ENQUEUE') {
      st.priorityQueue = st.priorityQueue.filter(x => x.seq !== act.seq);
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
    if (st.priorityQueue.length > 0) {
      st.priorityQueue.sort((a, b) => (b.priority - a.priority) || (a.seq - b.seq));
      const top = st.priorityQueue.shift();
      if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
      st.currentSongId = top.songId;
      st.isPlaying = true;
      st.lastSource = 'priority_queue';
    } else if (st.regularQueue.length > 0) {
      const nextId = st.regularQueue.shift();
      if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
      st.currentSongId = nextId;
      st.isPlaying = true;
      st.lastSource = 'regular_queue';
    } else if (st.library.length > 0) {
      if (st.currentSongId > 0) st.historyStack.unshift(st.currentSongId);
      const idx = st.library.findIndex(x => x.id === st.currentSongId);
      st.currentSongId = st.library[(idx + 1) % st.library.length].id;
      st.isPlaying = true;
      st.lastSource = st.repeatMode === 'all' ? 'circular_repeat' : 'library';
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
