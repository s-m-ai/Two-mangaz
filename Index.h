import React, { useState, useEffect, useCallback } from 'react';
import { 
  User, LogIn, Plus, Trash2, BookOpen, 
  ChevronLeft, Image as ImageIcon, X, Settings, Pencil, AlertTriangle, 
  ArrowLeft, ArrowRight 
} from 'lucide-react';
import { initializeApp, getApps, getApp } from 'firebase/app';
import { 
  getAuth, signInAnonymously, onAuthStateChanged, signInWithCustomToken 
} from 'firebase/auth';
import { 
  getFirestore, collection, addDoc, doc, deleteDoc, onSnapshot, updateDoc,
  query, orderBy, serverTimestamp, getDocs, where 
} from 'firebase/firestore';

// --- Configuration Logic for Vercel/Local ---
const getFirebaseConfig = () => {
  const envConfig = typeof process !== 'undefined' ? process.env.NEXT_PUBLIC_FIREBASE_CONFIG : null;
  const globalConfig = typeof __firebase_config !== 'undefined' ? __firebase_config : null;
  
  try {
    return JSON.parse(envConfig || globalConfig || '{}');
  } catch (e) {
    console.error("Firebase config parse error", e);
    return {};
  }
};

const firebaseConfig = getFirebaseConfig();
const appId = (typeof process !== 'undefined' ? process.env.NEXT_PUBLIC_APP_ID : null) || (typeof __app_id !== 'undefined' ? __app_id : 'default-app-id');

// Initialize Firebase once
const app = !getApps().length ? initializeApp(firebaseConfig) : getApp();
const auth = getAuth(app);
const db = getFirestore(app);

export default function App() {
  // --- States ---
  const [user, setUser] = useState(null);
  const [isAdmin, setIsAdmin] = useState(false); 
  const isDark = true; // โหมดมืดถาวรตามคำขอ
  const [view, setView] = useState('home');
  const [showLogin, setShowLogin] = useState(false);
  const [isLoading, setIsLoading] = useState(true);
  
  const [mangas, setMangas] = useState([]);
  const [chapters, setChapters] = useState([]);
  const [selectedManga, setSelectedManga] = useState(null);
  const [selectedChapter, setSelectedChapter] = useState(null);
  const [navChapters, setNavChapters] = useState({ prev: null, next: null });

  // Admin States
  const [newManga, setNewManga] = useState({ title: '', cover: '' });
  const [newChapter, setNewChapter] = useState({ mangaId: '', title: '', pages: '' });
  const [editingChapter, setEditingChapter] = useState(null);
  const [confirmModal, setConfirmModal] = useState({ isOpen: false, title: '', message: '', action: null });

  // --- Auth Effect ---
  useEffect(() => {
    const initAuth = async () => {
      const token = (typeof process !== 'undefined' ? process.env.NEXT_PUBLIC_INITIAL_AUTH_TOKEN : null) || (typeof __initial_auth_token !== 'undefined' ? __initial_auth_token : null);
      try {
        if (token) {
          await signInWithCustomToken(auth, token);
        } else {
          await signInAnonymously(auth);
        }
      } catch (err) {
        console.error("Auth error", err);
      } finally {
        setIsLoading(false);
      }
    };

    const unsubscribe = onAuthStateChanged(auth, (u) => setUser(u));
    initAuth();
    return () => unsubscribe();
  }, []);

  // --- Data Sync ---
  useEffect(() => {
    if (!user) return;
    const q = query(collection(db, 'artifacts', appId, 'public', 'data', 'mangas'), orderBy('createdAt', 'desc'));
    const unsubscribe = onSnapshot(q, (snap) => {
      setMangas(snap.docs.map(d => ({ id: d.id, ...d.data() })));
    });
    return () => unsubscribe();
  }, [user]);

  useEffect(() => {
    if (!user) return;
    const q = query(collection(db, 'artifacts', appId, 'public', 'data', 'chapters'), orderBy('order', 'asc'));
    const unsubscribe = onSnapshot(q, (snap) => {
      setChapters(snap.docs.map(d => ({ id: d.id, ...d.data() })));
    });
    return () => unsubscribe();
  }, [user]);

  // --- Handlers ---
  const openReader = useCallback((chapter) => {
    const related = chapters.filter(c => c.mangaId === chapter.mangaId);
    const idx = related.findIndex(c => c.id === chapter.id);
    
    setSelectedChapter(chapter);
    setNavChapters({
      prev: idx > 0 ? related[idx - 1] : null,
      next: idx < related.length - 1 ? related[idx + 1] : null
    });
    setView('read');
    window.scrollTo({ top: 0, behavior: 'smooth' });
  }, [chapters]);

  const handleAddManga = async (e) => {
    e.preventDefault();
    if (!newManga.title || !newManga.cover) return;
    await addDoc(collection(db, 'artifacts', appId, 'public', 'data', 'mangas'), {
      ...newManga,
      createdAt: serverTimestamp()
    });
    setNewManga({ title: '', cover: '' });
  };

  const handleAddChapter = async (e) => {
    e.preventDefault();
    if (!newChapter.mangaId || !newChapter.title) return;
    const pages = newChapter.pages.split(',').map(p => p.trim()).filter(p => p);
    await addDoc(collection(db, 'artifacts', appId, 'public', 'data', 'chapters'), {
      mangaId: newChapter.mangaId,
      title: newChapter.title,
      pages,
      order: Date.now(),
      createdAt: serverTimestamp()
    });
    setNewChapter({ ...newChapter, title: '', pages: '' });
  };

  const deleteManga = async (id) => {
    const related = chapters.filter(c => c.mangaId === id);
    for (const c of related) {
      await deleteDoc(doc(db, 'artifacts', appId, 'public', 'data', 'chapters', c.id));
    }
    await deleteDoc(doc(db, 'artifacts', appId, 'public', 'data', 'mangas', id));
    setConfirmModal({ isOpen: false });
  };

  // --- Render Helpers ---
  if (isLoading) return <div className="min-h-screen bg-gray-900 flex items-center justify-center"><div className="animate-spin rounded-full h-12 w-12 border-t-2 border-orange-500"></div></div>;

  return (
    <div className="min-h-screen bg-gray-950 text-gray-100 font-sans selection:bg-orange-500/30">
      {/* Navigation */}
      {view !== 'read' && (
        <nav className="sticky top-0 z-40 w-full p-4 bg-gray-900/80 backdrop-blur-md border-b border-gray-800 flex justify-between items-center">
          <div className="flex items-center gap-2 cursor-pointer group" onClick={() => { setView('home'); setSelectedManga(null); }}>
            <div className="bg-orange-500 p-1.5 rounded-lg group-hover:rotate-12 transition-transform">
              <BookOpen className="text-white w-6 h-6" />
            </div>
            <h1 className="text-xl font-black tracking-tighter">TWO-<span className="text-orange-500">MANGA</span></h1>
          </div>
          <div className="flex items-center gap-3">
            {isAdmin && (
              <button onClick={() => setView('admin')} className="p-2 hover:bg-gray-800 rounded-full transition-colors">
                <Settings size={20} className="text-gray-400" />
              </button>
            )}
            {isAdmin ? (
              <button onClick={handleLogout} className="text-xs font-bold text-red-500 uppercase tracking-widest">Logout</button>
            ) : (
              <button onClick={() => setShowLogin(true)} className="bg-orange-500 hover:bg-orange-600 px-4 py-2 rounded-full text-sm font-bold flex items-center gap-2 shadow-lg shadow-orange-500/20 transition-all">
                <User size={16} /> Login
              </button>
            )}
          </div>
        </nav>
      )}

      {/* Main Content */}
      <main className="pb-10">
        {view === 'home' && (
          <div className="max-w-7xl mx-auto p-6">
            <div className="flex items-center gap-3 mb-8">
              <div className="h-8 w-1 bg-orange-500 rounded-full"></div>
              <h2 className="text-2xl font-bold">อัปเดตล่าสุด</h2>
            </div>
            <div className="grid grid-cols-2 md:grid-cols-4 lg:grid-cols-6 gap-6">
              {mangas.map(m => (
                <div key={m.id} onClick={() => { setSelectedManga(m); setView('detail'); }} className="group cursor-pointer">
                  <div className="relative aspect-[3/4] rounded-2xl overflow-hidden shadow-xl">
                    <img src={m.cover} className="w-full h-full object-cover group-hover:scale-110 transition-transform duration-500" alt={m.title} />
                    <div className="absolute inset-0 bg-gradient-to-t from-gray-950 via-transparent opacity-60"></div>
                    <div className="absolute bottom-3 left-3 right-3 text-xs font-bold text-white uppercase bg-orange-500 w-fit px-2 py-1 rounded">Update</div>
                  </div>
                  <h3 className="mt-3 font-bold text-sm line-clamp-1 group-hover:text-orange-500 transition-colors">{m.title}</h3>
                </div>
              ))}
            </div>
          </div>
        )}

        {view === 'detail' && selectedManga && (
          <div className="max-w-4xl mx-auto p-6">
            <button onClick={() => setView('home')} className="flex items-center gap-2 text-gray-400 hover:text-white mb-8 transition-colors">
              <ChevronLeft size={20} /> กลับหน้าหลัก
            </button>
            <div className="flex flex-col md:flex-row gap-10">
              <img src={selectedManga.cover} className="w-full md:w-64 rounded-3xl shadow-2xl sticky top-24 h-fit" alt="" />
              <div className="flex-1">
                <h1 className="text-4xl font-black mb-4">{selectedManga.title}</h1>
                <div className="flex gap-2 mb-6">
                  <span className="bg-orange-500/10 text-orange-500 border border-orange-500/20 px-3 py-1 rounded-full text-xs font-bold">Action</span>
                  <span className="bg-gray-800 text-gray-400 px-3 py-1 rounded-full text-xs font-bold">Ongoing</span>
                </div>
                <div className="space-y-3">
                  <h3 className="text-lg font-bold flex items-center gap-2 mb-4">
                    <BookOpen size={18} className="text-orange-500" /> ตอนทั้งหมด
                  </h3>
                  {chapters.filter(c => c.mangaId === selectedManga.id).reverse().map(c => (
                    <div key={c.id} onClick={() => openReader(c)} className="bg-gray-900 border border-gray-800 p-4 rounded-xl flex justify-between items-center hover:border-orange-500/50 hover:bg-gray-800 transition-all cursor-pointer group">
                      <span className="font-bold group-hover:text-orange-500">{c.title}</span>
                      <ArrowRight size={16} className="text-gray-600 group-hover:text-orange-500" />
                    </div>
                  ))}
                </div>
              </div>
            </div>
          </div>
        )}

        {view === 'read' && selectedChapter && (
          <div className="bg-black min-h-screen">
            <div className="sticky top-0 z-50 bg-gray-900/90 backdrop-blur-md p-4 flex justify-between items-center border-b border-gray-800">
              <button onClick={() => setView('detail')} className="p-2 hover:bg-gray-800 rounded-full transition-colors"><ChevronLeft /></button>
              <h2 className="font-bold truncate max-w-[200px]">{selectedChapter.title}</h2>
              <div className="w-10"></div>
            </div>
            <div className="flex flex-col items-center">
              {selectedChapter.pages?.map((url, i) => (
                <img key={i} src={url} className="w-full max-w-3xl" loading="lazy" alt={`page-${i}`} />
              ))}
            </div>
            {/* Bottom Nav */}
            <div className="fixed bottom-0 left-0 right-0 p-4 bg-gray-900/95 border-t border-gray-800 flex justify-center gap-4">
              <button 
                onClick={() => openReader(navChapters.prev)} 
                disabled={!navChapters.prev}
                className="flex-1 max-w-[120px] bg-gray-800 disabled:opacity-30 p-3 rounded-xl flex items-center justify-center gap-2 font-bold"
              >
                <ArrowLeft size={18} /> <span className="hidden sm:inline">ก่อนหน้า</span>
              </button>
              <button 
                onClick={() => setView('detail')}
                className="flex-1 max-w-[120px] bg-orange-500 p-3 rounded-xl flex items-center justify-center gap-2 font-bold shadow-lg shadow-orange-500/20"
              >
                <BookOpen size={18} /> <span className="hidden sm:inline">สารบัญ</span>
              </button>
              <button 
                onClick={() => openReader(navChapters.next)} 
                disabled={!navChapters.next}
                className="flex-1 max-w-[120px] bg-gray-800 disabled:opacity-30 p-3 rounded-xl flex items-center justify-center gap-2 font-bold"
              >
                <span className="hidden sm:inline">ถัดไป</span> <ArrowRight size={18} />
              </button>
            </div>
          </div>
        )}

        {view === 'admin' && isAdmin && (
          <div className="max-w-6xl mx-auto p-6 space-y-8">
            <div className="flex items-center justify-between">
              <h1 className="text-3xl font-black">Admin Management</h1>
              <button onClick={() => setView('home')} className="text-gray-400 hover:text-white underline">Back to Store</button>
            </div>
            
            <div className="grid md:grid-cols-2 gap-8">
              {/* Form Add Manga */}
              <div className="bg-gray-900 p-8 rounded-3xl border border-gray-800">
                <h2 className="text-xl font-bold mb-6 flex items-center gap-2"><Plus className="text-orange-500"/> เพิ่มเรื่องใหม่</h2>
                <form onSubmit={handleAddManga} className="space-y-4">
                  <input className="w-full bg-gray-800 border-gray-700 rounded-xl p-3 focus:ring-2 focus:ring-orange-500 outline-none" placeholder="ชื่อมังงะ" value={newManga.title} onChange={e => setNewManga({...newManga, title: e.target.value})} required />
                  <input className="w-full bg-gray-800 border-gray-700 rounded-xl p-3 focus:ring-2 focus:ring-orange-500 outline-none" placeholder="URL หน้าปก" value={newManga.cover} onChange={e => setNewManga({...newManga, cover: e.target.value})} required />
                  <button className="w-full bg-orange-500 hover:bg-orange-600 p-4 rounded-xl font-bold transition-all shadow-lg shadow-orange-500/20">บันทึกข้อมูลมังงะ</button>
                </form>
              </div>

              {/* Form Add Chapter */}
              <div className="bg-gray-900 p-8 rounded-3xl border border-gray-800">
                <h2 className="text-xl font-bold mb-6 flex items-center gap-2"><BookOpen className="text-orange-500"/> เพิ่มตอนใหม่</h2>
                <form onSubmit={handleAddChapter} className="space-y-4">
                  <select className="w-full bg-gray-800 border-gray-700 rounded-xl p-3 outline-none" value={newChapter.mangaId} onChange={e => setNewChapter({...newChapter, mangaId: e.target.value})} required>
                    <option value="">เลือกมังงะ...</option>
                    {mangas.map(m => <option key={m.id} value={m.id}>{m.title}</option>)}
                  </select>
                  <input className="w-full bg-gray-800 border-gray-700 rounded-xl p-3 focus:ring-2 focus:ring-orange-500 outline-none" placeholder="ชื่อตอน (เช่น ตอนที่ 1)" value={newChapter.title} onChange={e => setNewChapter({...newChapter, title: e.target.value})} required />
                  <textarea className="w-full bg-gray-800 border-gray-700 rounded-xl p-3 h-24 focus:ring-2 focus:ring-orange-500 outline-none" placeholder="URL รูปภาพ (คั่นด้วยจุลภาค ,)" value={newChapter.pages} onChange={e => setNewChapter({...newChapter, pages: e.target.value})} required />
                  <button className="w-full bg-gray-100 text-gray-900 hover:bg-white p-4 rounded-xl font-bold transition-all">อัปโหลดตอน</button>
                </form>
              </div>
            </div>

            {/* Content Lists */}
            <div className="bg-gray-900 rounded-3xl border border-gray-800 overflow-hidden">
              <div className="p-6 border-b border-gray-800 bg-gray-800/50">
                <h3 className="font-bold">รายการมังงะทั้งหมด</h3>
              </div>
              <div className="divide-y divide-gray-800">
                {mangas.map(m => (
                  <div key={m.id} className="p-4 flex justify-between items-center hover:bg-gray-800/30 transition-colors">
                    <div className="flex items-center gap-4">
                      <img src={m.cover} className="w-12 h-16 rounded object-cover" alt="" />
                      <span className="font-bold">{m.title}</span>
                    </div>
                    <button onClick={() => setConfirmModal({ isOpen: true, title: 'ลบมังงะ?', message: `ต้องการลบ ${m.title} และตอนทั้งหมดหรือไม่?`, action: () => deleteManga(m.id) })} className="text-red-500 p-2 hover:bg-red-500/10 rounded-lg">
                      <Trash2 size={20} />
                    </button>
                  </div>
                ))}
              </div>
            </div>
          </div>
        )}
      </main>

      {/* Modals */}
      {showLogin && (
        <div className="fixed inset-0 z-[100] bg-gray-950/80 backdrop-blur-sm flex items-center justify-center p-6">
          <div className="bg-gray-900 w-full max-w-sm p-8 rounded-3xl border border-gray-800 shadow-2xl">
            <div className="flex justify-between items-center mb-6">
              <h2 className="text-xl font-black italic">LOGIN ADMIN</h2>
              <button onClick={() => setShowLogin(false)}><X/></button>
            </div>
            <input 
              type="password" 
              className="w-full bg-gray-800 border-gray-700 rounded-xl p-4 mb-4 focus:ring-2 focus:ring-orange-500 outline-none" 
              placeholder="Admin Password..." 
              autoFocus
              onKeyDown={(e) => {
                if (e.key === 'Enter' && e.target.value === 'admin123') {
                  setIsAdmin(true);
                  setShowLogin(false);
                }
              }}
            />
            <p className="text-xs text-gray-500 text-center">Enter password and press Enter to confirm</p>
          </div>
        </div>
      )}

      {confirmModal.isOpen && (
        <div className="fixed inset-0 z-[100] bg-gray-950/80 backdrop-blur-sm flex items-center justify-center p-6">
          <div className="bg-gray-900 w-full max-w-sm p-8 rounded-3xl border border-gray-800 shadow-2xl text-center">
            <div className="bg-red-500/10 w-16 h-16 rounded-full flex items-center justify-center mx-auto mb-4 border border-red-500/20">
              <AlertTriangle className="text-red-500" size={32} />
            </div>
            <h2 className="text-xl font-bold mb-2">{confirmModal.title}</h2>
            <p className="text-gray-400 mb-8 text-sm">{confirmModal.message}</p>
            <div className="grid grid-cols-2 gap-4">
              <button onClick={() => setConfirmModal({ isOpen: false })} className="p-3 bg-gray-800 rounded-xl font-bold">ยกเลิก</button>
              <button onClick={confirmModal.action} className="p-3 bg-red-600 rounded-xl font-bold shadow-lg shadow-red-600/20">ยืนยันการลบ</button>
            </div>
          </div>
        </div>
      )}
    </div>
  );
}

function handleLogout() {
  window.location.reload(); // Simple way for demo
}
