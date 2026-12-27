// Skins: a Original vem no .exe; as outras são ficheiros .qskin em %APPDATA%\Qat\skins
struct Skin{ std::string id, sha; std::wstring en, pt; };
static std::vector<Skin> lista; static std::string skinId="original";
static std::wstring pasta(){ wchar_t p[MAX_PATH]; GetEnvironmentVariableW(L"APPDATA",p,MAX_PATH);
  std::wstring d=std::wstring(p)+L"\\Qat"; CreateDirectoryW(d.c_str(),0); d+=L"\\skins"; CreateDirectoryW(d.c_str(),0); return d+L"\\"; }
static std::wstring largo(const std::string& s){ int n=MultiByteToWideChar(CP_UTF8,0,s.data(),s.size(),0,0); std::wstring w(n,0); MultiByteToWideChar(CP_UTF8,0,s.data(),s.size(),&w[0],n); return w; }
static std::wstring caminho(const std::string& id){ return pasta()+largo(id)+L".qskin"; }
static std::string lerFicheiro(const std::wstring& f){ std::string d; HANDLE h=CreateFileW(f.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(h==INVALID_HANDLE_VALUE) return d; DWORD t=GetFileSize(h,0),n=0; d.resize(t); if(!ReadFile(h,&d[0],t,&n,0)||n!=t) d.clear(); CloseHandle(h); return d; }
static bool gravarFicheiro(const std::wstring& f,const std::string& d){ std::wstring t=f+L".tmp"; DWORD n=0;
  HANDLE h=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); if(h==INVALID_HANDLE_VALUE) return false;
  bool ok=WriteFile(h,d.data(),d.size(),&n,0)&&n==d.size(); CloseHandle(h); return ok&&MoveFileExW(t.c_str(),f.c_str(),MOVEFILE_REPLACE_EXISTING); }
static std::vector<Skin> lerLista(const std::string& txt){   // id|sha256|nome en|nome pt
  std::vector<Skin> v; size_t i=0;
  while(i<txt.size()){ size_t f=txt.find('\n',i); if(f==std::string::npos) f=txt.size(); std::string l=txt.substr(i,f-i); i=f+1;
    if(!l.empty()&&l.back()=='\r') l.pop_back();
    size_t a=l.find('|'), b=l.find('|',a+1), c=l.find('|',b+1); if(a==std::string::npos||b==std::string::npos||c==std::string::npos) continue;
    Skin s={l.substr(0,a),l.substr(a+1,b-a-1),largo(l.substr(b+1,c-b-1)),largo(l.substr(c+1))};
    bool ok=!s.id.empty()&&s.id!="original"; for(char ch:s.id) ok=ok&&(isalnum((unsigned char)ch)||ch=='_'); if(ok) v.push_back(s); }
  return v; }
static bool instalada(const std::string& id){ return id=="original"||GetFileAttributesW(caminho(id).c_str())!=INVALID_FILE_ATTRIBUTES; }
static Bitmap* deMemoria(const void* p,size_t t){ HGLOBAL m=GlobalAlloc(GMEM_MOVEABLE,t); memcpy(GlobalLock(m),p,t); GlobalUnlock(m);
  IStream* s; CreateStreamOnHGlobal(m,TRUE,&s); Bitmap* b=new Bitmap(s); s->Release(); 
  Bitmap* c=new Bitmap(b->GetWidth(),b->GetHeight(),PixelFormat32bppPARGB); { Graphics g(c); g.DrawImage(b,0,0,b->GetWidth(),b->GetHeight()); } delete b; return c; }
typedef std::map<std::string,std::pair<size_t,size_t>> Indice;
static Indice indice(const std::string& d){   // "QSK1", n, depois: tam_nome, nome, tam, dados
  Indice m; if(d.size()<8||d.compare(0,4,"QSK1")) return m; size_t p=8; uint32_t n; memcpy(&n,&d[4],4);
  for(uint32_t i=0;i<n&&p<d.size();i++){ BYTE k=d[p++]; if(p+k+4>d.size()) break; std::string nome=d.substr(p,k); p+=k; uint32_t t; memcpy(&t,&d[p],4); p+=4;
    if(p+t>d.size()) break; m[nome]={p,t}; p+=t; }
  return m; }
static void carregarSkin(){
  for(auto& a:anim) for(Bitmap* b:a.second) delete b; anim.clear(); for(Bitmap* b:poses) delete b; poses.clear();
  std::string d; Indice ix; if(skinId!="original"){ d=lerFicheiro(caminho(skinId)); ix=indice(d); }
  bool orig=!ix.count("idle_00")||!ix.count("P_0");
  auto obter=[&](const std::string& n)->Bitmap*{
    if(orig) return carregar(n[0]=='P'&&n[1]=='_'?"P0_"+n.substr(2):"F0_"+n);
    auto i=ix.find(n); return i==ix.end()?0:deMemoria(&d[i->second.first],i->second.second); };
  const char* nomes[]={"idle","blink","typing","fast","surpresa","amor","feliz","zangado","sleep","sono","cansado","choro","curioso","tonto","brilho","esforco"};
  for(auto n:nomes) for(int i=0;;i++){ char f[32]; wsprintfA(f,"%s_%02d",n,i); Bitmap* b=obter(f); if(!b) break; anim[n].push_back(b); }
  for(int i=0;i<NPOSES;i++){ Bitmap* b=obter("P_"+std::to_string(i)); poses.push_back(b?b:new Bitmap(1,1)); }
  auto naTela=[&](const char* nome,const char* pose){   // pose solta, sem mesa
    for(int i=0;i<NPOSES;i++) if(!strcmp(KEYS[i],pose)){ Bitmap* p=poses[i]; int w=p->GetWidth(),h=p->GetHeight();
      Bitmap* c=new Bitmap(300,250,PixelFormat32bppPARGB); Graphics g(c); float k=fminf(1.f,fminf(280.f/w,225.f/h));
      g.DrawImage(p,RectF(150-w*k/2,240-h*k,w*k,h*k)); anim[nome].push_back(c); } };
  naTela("abraco","coracao"); naTela("danca","acenar"); }

static std::string favs=";";
static std::string lerTexto(const wchar_t* k){ char b[4096]={0}; DWORD t=sizeof b-1; RegGetValueA(HKEY_CURRENT_USER,"Software\\Qat",k[0]==L's'?"skinid":"favoritas",RRF_RT_REG_SZ,0,b,&t); return b; }
static void gravarTexto(const char* k,const std::string& v){ RegSetKeyValueA(HKEY_CURRENT_USER,"Software\\Qat",k,REG_SZ,v.c_str(),v.size()+1); }

// ---------- janela de skins ----------
static HWND js=0, pesq=0; static int rolar=0; static bool soFavs=false;
static std::map<std::string,Bitmap*> minis; static std::vector<Skin> visiveis;
static std::wstring simples(std::wstring s){ if(!s.empty()) CharLowerW(&s[0]);
  const wchar_t *de=L"áàâãäéèêëíìîïóòôõöúùûüç", *pa=L"aaaaaeeeeiiiiooooouuuuc";
  for(auto& c:s) if(const wchar_t* p=wcschr(de,c)) if(c) c=pa[p-de]; return s; }
static Bitmap* mini(const std::string& id){
  auto it=minis.find(id); if(it!=minis.end()) return it->second;
  int k=0; while(k<NPOSES&&strcmp(KEYS[k],"neutro")) k++;
  Bitmap* b=0; if(id=="original") b=carregar("P0_"+std::to_string(k));
  else { std::string d=lerFicheiro(caminho(id)); Indice ix=indice(d); auto i=ix.find("P_"+std::to_string(k)); if(i!=ix.end()) b=deMemoria(&d[i->second.first],i->second.second); }
  return minis[id]=b; }
static int S(int v){ return (int)(v*esc); }
static void filtrar(){
  wchar_t q[100]={0}; GetWindowTextW(pesq,q,99); std::wstring p=simples(q);
  std::vector<Skin> todas={{"original","",L"Original",L"Original"}}; for(auto& s:lista) if(instalada(s.id)) todas.push_back(s);
  visiveis.clear();
  for(auto& s:todas) if((!soFavs||favs.find(";"+s.id+";")!=std::string::npos) && (simples(s.en).find(p)!=std::wstring::npos||simples(s.pt).find(p)!=std::wstring::npos)) visiveis.push_back(s);
  RECT r; GetClientRect(js,&r); int total=(visiveis.size()+4)/5*S(132), pg=r.bottom-S(52);
  if(rolar>total-pg) rolar=total-pg; if(rolar<0) rolar=0;
  SCROLLINFO si={sizeof si,SIF_RANGE|SIF_PAGE|SIF_POS|SIF_DISABLENOSCROLL,0,total-1,(UINT)pg,rolar}; SetScrollInfo(js,SB_VERT,&si,TRUE);
  InvalidateRect(js,0,FALSE); }
static void pintar(HDC hdc){
  RECT r; GetClientRect(js,&r); Bitmap tela(r.right,r.bottom); { Graphics g(&tela);
  g.Clear(Color(246,244,250)); g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
  FontFamily ff(L"Segoe UI"); Font f(&ff,13*esc,FontStyleRegular,UnitPixel), fe(&ff,20*esc,FontStyleRegular,UnitPixel);
  StringFormat meio; meio.SetAlignment(StringAlignmentCenter); meio.SetTrimming(StringTrimmingEllipsisCharacter); meio.SetFormatFlags(StringFormatFlagsNoWrap);
  SolidBrush tinta(Color(30,20,30)), branco(Color(255,255,255)), roxo(Color(124,92,220)), cinza(Color(190,185,200)), ouro(Color(240,175,20));
  for(int i=0;i<(int)visiveis.size();i++){ Skin& s=visiveis[i]; int x=S(10)+i%5*S(116), y=S(52)+i/5*S(132)-rolar; if(y>r.bottom||y+S(132)<S(52)) continue;
    g.FillRectangle(&branco,x,y,S(108),S(124)); if(s.id==skinId){ Pen p(Color(124,92,220),3*esc); g.DrawRectangle(&p,x,y,S(108),S(124)); }
    if(Bitmap* b=mini(s.id)){ float k=fminf((float)S(96)/b->GetWidth(),(float)S(88)/b->GetHeight()), w=b->GetWidth()*k, h=b->GetHeight()*k;
      g.DrawImage(b,RectF(x+S(54)-w/2,y+S(52)-h/2,w,h)); }
    g.DrawString(TX(s.en.c_str(),s.pt.c_str()),-1,&f,RectF(x,y+S(100),S(108),S(20)),&meio,&tinta);
    bool fv=favs.find(";"+s.id+";")!=std::string::npos;
    g.DrawString(fv?L"★":L"☆",-1,&fe,PointF(x+S(82),y+S(2)),fv?&ouro:&cinza); }
  SolidBrush fundo(Color(246,244,250)); g.FillRectangle(&fundo,0,0,(int)r.right,S(52));
  g.FillEllipse(soFavs?&roxo:&cinza,S(380),S(16),S(20),S(20)); g.FillEllipse(soFavs?&roxo:&cinza,S(400),S(16),S(20),S(20)); g.FillRectangle(soFavs?&roxo:&cinza,S(390),S(16),S(20),S(20));
  g.FillEllipse(&branco,soFavs?S(402):S(382),S(18),S(16),S(16));
  g.DrawString(TX(L"Favourites only",L"Só favoritas"),-1,&f,PointF(S(428),S(17)),&tinta); }
  Graphics(hdc).DrawImage(&tela,0,0); }
static LRESULT CALLBACK procSkins(HWND h,UINT msg,WPARAM w,LPARAM l){
  switch(msg){
    case WM_PAINT:{ PAINTSTRUCT p; pintar(BeginPaint(h,&p)); EndPaint(h,&p); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_COMMAND: if(HIWORD(w)==EN_CHANGE && pesq){ rolar=0; filtrar(); } return 0;
    case WM_MOUSEWHEEL: rolar-=GET_WHEEL_DELTA_WPARAM(w)*S(66)/120; filtrar(); return 0;
    case WM_VSCROLL:{ SCROLLINFO si={sizeof si,SIF_ALL}; GetScrollInfo(h,SB_VERT,&si); int c=LOWORD(w);
      if(c==SB_THUMBTRACK) rolar=si.nTrackPos; else if(c==SB_LINEUP) rolar-=S(40); else if(c==SB_LINEDOWN) rolar+=S(40);
      else if(c==SB_PAGEUP) rolar-=si.nPage; else if(c==SB_PAGEDOWN) rolar+=si.nPage; filtrar(); return 0; }
    case WM_LBUTTONDOWN:{ int x=GET_X_LPARAM(l), y=GET_Y_LPARAM(l);
      if(y<S(52)){ if(x>=S(380)){ soFavs=!soFavs; rolar=0; filtrar(); } return 0; }
      int col=(x-S(10))/S(116), i=(y-S(52)+rolar)/S(132)*5+col; if(x<S(10)||col>4||i>=(int)visiveis.size()) return 0;
      std::string id=visiveis[i].id; int cx=x-S(10)-col*S(116), cy=(y-S(52)+rolar)%S(132);
      if(cx>S(76)&&cy<S(30)){ size_t p=favs.find(";"+id+";"); if(p!=std::string::npos) favs.erase(p,id.size()+1); else favs+=id+";"; gravarTexto("favoritas",favs); filtrar(); }
      else if(cx<=S(108)&&cy<=S(124)){ skinId=id; gravarTexto("skinid",id); carregarSkin(); InvalidateRect(h,0,FALSE); }
      return 0; }
    case WM_DESTROY: js=pesq=0; return 0; }
  return DefWindowProcW(h,msg,w,l); }
static void janelaSkins(){
  if(js){ SetForegroundWindow(js); return; }
  HINSTANCE hi=GetModuleHandle(0); WNDCLASSW wc={}; wc.lpfnWndProc=procSkins; wc.hInstance=hi; wc.lpszClassName=L"QatSkins";
  wc.hCursor=LoadCursor(0,IDC_ARROW); wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
  DWORD est=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_VSCROLL|WS_CLIPCHILDREN; RECT r={0,0,S(592),S(460)}; AdjustWindowRect(&r,est,FALSE);
  int w=r.right-r.left+GetSystemMetrics(SM_CXVSCROLL), a=r.bottom-r.top; rolar=0; soFavs=false;
  js=CreateWindowExW(0,L"QatSkins",TX(L"Qat - Skins",L"Qat - Skins"),est,(GetSystemMetrics(SM_CXSCREEN)-w)/2,(GetSystemMetrics(SM_CYSCREEN)-a)/2,w,a,0,0,hi,0);
  pesq=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,S(10),S(13),S(340),S(26),js,0,hi,0);
  static HFONT fonte=CreateFontW(-S(15),0,0,0,0,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  SendMessageW(pesq,WM_SETFONT,(WPARAM)fonte,TRUE); SendMessageW(pesq,0x1501,TRUE,(LPARAM)TX(L"Search...",L"Pesquisar..."));
  filtrar(); ShowWindow(js,SW_SHOW); SetForegroundWindow(js); SetFocus(pesq); }
static void skinsMudaram(){ for(auto& m:minis) delete m.second; minis.clear(); carregarSkin(); if(js) filtrar(); }

static const wchar_t* RUN=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static bool noArranque(){ return !RegGetValueW(HKEY_CURRENT_USER,RUN,L"Qat",RRF_RT_REG_SZ,0,0,0); }
static void arranque(bool v){ if(v){ wchar_t p[2048]={L'"'}; GetModuleFileNameW(0,p+1,2040); lstrcatW(p,L"\"");
    RegSetKeyValueW(HKEY_CURRENT_USER,RUN,L"Qat",REG_SZ,p,(lstrlenW(p)+1)*2); }
  else RegDeleteKeyValueW(HKEY_CURRENT_USER,RUN,L"Qat"); }
