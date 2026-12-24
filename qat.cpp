#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cmath>
#include <deque>
#include <map>
#include <string>
#include <vector>
using namespace Gdiplus;
typedef std::vector<Bitmap*> Anim;
#include "poses.h"

static std::map<std::string,Anim> anim; static std::vector<Bitmap*> poses;
static HWND win; static NOTIFYICONDATAW nid; static HMENU menuAtual;
static bool overlay=true, minimizado=false, cheio=false, premida[256];
static int estatico=-1, skin=0, idioma=0;   // idioma: 0 inglês, 1 português
static const wchar_t* TX(const wchar_t* en,const wchar_t* pt){ return idioma?pt:en; } static float esc=1;
static std::deque<ULONGLONG> teclas; static ULONGLONG ultima, troca, reacaoAte, piscar;
static std::string estado="idle", visivel="idle";
static int W,H;
struct Acao{ const char* f; int fps, ms, vel, salto; };   // f: poses (P:) ou animação com mesa
static const Acao ACOES[]={
 {"P:andar_1 andar_2 andar_3 andar_4",7,4000,55,0},{"P:correr_1 correr_2 correr_3 correr_4 correr_5",12,2500,190,0},
 {"P:saltar_1 saltar_2 saltar_3",3,1000,60,60},{"P:rolar_1 rolar_2",4,2500,0,0},{"P:sentado",1,3500,0,0},
 {"P:lamber sentado",3,2500,0,0},{"P:acenar sentado",3,2500,0,0},{"P:coracao",1,2500,0,0},{"P:espreitar",1,3000,0,0},
 {"P:caixa",1,4000,0,0},{"P:portatil",1,4000,0,0},{"P:dormir_1 dormir_2 dormir_3 dormir_4",1,6000,0,0},
 {"idle",1,2500,0,0},{"typing",12,3000,0,0},{"fast",24,2000,0,0},{"surpresa",1,1800,0,0},{"amor",1,2200,0,0},
 {"feliz",1,2000,0,0},{"zangado",1,1800,0,0},{"sono",1,2500,0,0},{"cansado",1,2200,0,0},{"choro",1,2200,0,0},
 {"curioso",1,2200,0,0},{"tonto",1,2200,0,0},{"brilho",1,2200,0,0},{"esforco",1,1800,0,0}};
static bool livre=false, arrasto=false; static int acao=4, dir=1; static float posX=0;

static Bitmap* carregar(const std::string& n){
  HRSRC r=FindResourceA(0,n.c_str(),(LPCSTR)RT_RCDATA); if(!r) return 0;
  DWORD t=SizeofResource(0,r); HGLOBAL m=GlobalAlloc(GMEM_MOVEABLE,t);
  memcpy(GlobalLock(m),LockResource(LoadResource(0,r)),t); GlobalUnlock(m);
  IStream* s; CreateStreamOnHGlobal(m,TRUE,&s); return new Bitmap(s); }
static DWORD ler(const wchar_t* k,DWORD def){ DWORD v,t=4; return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Qat",k,RRF_RT_REG_DWORD,0,&v,&t)?def:v; }
static void gravar(const wchar_t* k,DWORD v){ RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Qat",k,REG_DWORD,&v,4); }

static void carregarSkin(){
  for(auto& a:anim) for(Bitmap* b:a.second) delete b; anim.clear();
  for(Bitmap* b:poses) delete b; poses.clear();
  const char* nomes[]={"idle","blink","typing","fast","surpresa","amor","feliz","zangado","sleep","sono","cansado","choro","curioso","tonto","brilho","esforco"};
  for(auto n:nomes) for(int i=0;;i++){ char f[32]; wsprintfA(f,"F%d_%s_%02d",skin,n,i); Bitmap* b=carregar(f); if(!b) break; anim[n].push_back(b); }
  for(int i=0;i<NPOSES;i++) poses.push_back(carregar("P"+std::to_string(skin)+"_"+std::to_string(i))); }
static HBITMAP dib(int w,int h,void** bits){
  BITMAPINFO b={{sizeof(BITMAPINFOHEADER),w,-h,1,32}}; return CreateDIBSection(0,&b,DIB_RGB_COLORS,bits,0,0); }

static void desenharLivre(Graphics& g,ULONGLONG t){
  const Acao& a=ACOES[acao]; std::vector<Bitmap*> fr; std::string f=a.f;
  if(f[0]=='P'){ f=f.substr(2)+" "; size_t p;
    while((p=f.find(' '))!=std::string::npos){ for(int i=0;i<NPOSES;i++) if(f.substr(0,p)==KEYS[i]) fr.push_back(poses[i]); f.erase(0,p+1); } }
  else fr=anim[f];
  double s=(t-troca)/1000.0, q=fmin(1.0,(t-troca)/(double)a.ms);
  Bitmap* b=fr[a.salto?(int)fmin(q*fr.size(),fr.size()-1.0):(int)(s*a.fps)%fr.size()];
  double sq=s<.24?.09*sin(3.14159*s/.24):0, resp=.012*sin(s*2.6);
  g.TranslateTransform(150,264-a.salto*sin(3.14159*q));
  g.ScaleTransform((a.vel?dir:1)*(1+sq*.6),1+resp-sq);
  if(a.f[0]=='P'){ float w=b->GetWidth(),h=b->GetHeight(),k=fminf(1.f,200.f/h); g.DrawImage(b,RectF(-w*k/2,-h*k,w*k,h*k)); }
  else g.DrawImage(b,RectF(-150,-244,300,250)); }
static void passoLivre(ULONGLONG t){
  static ULONGLONG antes; float dt=fminf(.05f,(t-antes)/1000.f); antes=t;
  if(t-troca>=(ULONGLONG)ACOES[acao].ms){
    int n=sizeof(ACOES)/sizeof(*ACOES), nova; do nova=rand()%3?rand()%n:rand()%3; while(nova==acao);
    acao=nova; troca=t; dir=rand()%2?1:-1; }
  if(arrasto||menuAtual||!ACOES[acao].vel||!IsWindowVisible(win)) return;
  RECT w; GetWindowRect(win,&w); MONITORINFO m={sizeof m}; GetMonitorInfo(MonitorFromWindow(win,2),&m);
  if(fabsf(posX-w.left)>2) posX=w.left;
  posX+=dir*ACOES[acao].vel*esc*dt;
  if(posX<m.rcWork.left){ posX=m.rcWork.left; dir=1; }
  if(posX>m.rcWork.right-W){ posX=m.rcWork.right-W; dir=-1; }
  SetWindowPos(win,0,(int)posX,w.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE); }
static void modoLivre(bool v){
  livre=v; gravar(L"livre",v); troca=ultima=GetTickCount64(); teclas.clear(); estado=visivel="idle"; reacaoAte=0;
  if(!v){ RECT a; SystemParametersInfo(SPI_GETWORKAREA,0,&a,0);
    SetWindowPos(win,0,(int)ler(L"x",a.right-W),(int)ler(L"y",a.bottom-H),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE); } }
static void desenhar(){
  ULONGLONG t=GetTickCount64(); void* bits; HDC tela=GetDC(0), dc=CreateCompatibleDC(tela);
  HBITMAP bm=dib(W,H,&bits); HGDIOBJ old=SelectObject(dc,bm);
  { Bitmap alvo(W,H,W*4,PixelFormat32bppPARGB,(BYTE*)bits); Graphics g(&alvo);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.ScaleTransform(esc,esc);
    if(estatico>=0){ Bitmap* p=poses[estatico]; int w=p->GetWidth(),h=p->GetHeight();
      float k=fminf(1.f,fminf(290.f/w,260.f/h));
      g.DrawImage(p,RectF(150-w*k/2,264-h*k,w*k,h*k)); }
    else if(livre) desenharLivre(g,t);
    else { std::string n=visivel; if(n=="idle" && t>=piscar) n="blink";
      double s=t/1000.0; int fps=n=="typing"?18:n=="fast"?28:1; Anim& a=anim[n];
      int i=(int)fmod(s*fps,a.size());
      if(n=="sleep"){ int v[]={0,1,2,3,2,1}; i=v[(int)fmod(s*1.5,6)]; }
      double u=(t-troca)/240.0, sq=(u>=0&&u<1)?.09*sin(3.14159*u):0;
      double r=.012*sin(s*(visivel=="sleep"?1.6:2.6));
      GraphicsState st=g.Save(); g.TranslateTransform(150,264); g.ScaleTransform(1+sq*.6-r*.4,1+r-sq);
      g.DrawImage(a[i],RectF(-150,-244,300,250)); g.Restore(st);
      if(visivel=="sleep"){ FontFamily ff(L"Arial"); Font f(&ff,22,FontStyleBold,UnitPixel);
        for(int j=0;j<3;j++){ double q=fmod(s*.4+j/3.0,1.0);
          SolidBrush br(Color((BYTE)(255*sin(3.14159*q)),50,70,180));
          g.DrawString(L"z",-1,&f,PointF(210+q*40,95-q*70),&br); } } } }
  POINT z={0,0}; SIZE sz={W,H}; BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  UpdateLayeredWindow(win,tela,0,&sz,dc,&z,0,&bf,ULW_ALPHA);
  SelectObject(dc,old); DeleteObject(bm); DeleteDC(dc); ReleaseDC(0,tela); }

static void reagir(const char* n,int ms){ estado=n; reacaoAte=GetTickCount64()+ms; }
static void atividade(bool tecla){
  ULONGLONG t=GetTickCount64();
  if(visivel=="sleep") reagir("surpresa",900); else if(!tecla && teclas.empty()) reagir("feliz",600);
  if(tecla) teclas.push_back(t); ultima=t; }
static LRESULT CALLBACK teclado(int c,WPARAM w,LPARAM l){
  if(c==0){ BYTE k=((KBDLLHOOKSTRUCT*)l)->vkCode; bool desce=w==WM_KEYDOWN||w==WM_SYSKEYDOWN;
    if(desce && !premida[k]) atividade(true); premida[k]=desce; }
  return CallNextHookEx(0,c,w,l); }
static LRESULT CALLBACK rato(int c,WPARAM w,LPARAM l){
  if(c==0 && (w==WM_LBUTTONDOWN||w==WM_RBUTTONDOWN) && WindowFromPoint(((MSLLHOOKSTRUCT*)l)->pt)!=win) atividade(false);
  return CallNextHookEx(0,c,w,l); }

static bool ecraCheio(){
  HWND f=GetForegroundWindow(); if(!f||f==win||f==GetShellWindow()) return false;
  char c[64]={0}; GetClassNameA(f,c,63); std::string s=c;
  if(s=="Progman"||s=="WorkerW"||s=="Shell_TrayWnd") return false;
  if(IsZoomed(f) && (GetWindowLong(f,GWL_STYLE)&WS_CAPTION)==WS_CAPTION) return false;
  MONITORINFO m={sizeof m}; HMONITOR mf=MonitorFromWindow(f,2); GetMonitorInfo(mf,&m); RECT r; GetWindowRect(f,&r);
  return mf==MonitorFromWindow(win,2) && r.left<=m.rcMonitor.left && r.top<=m.rcMonitor.top && r.right>=m.rcMonitor.right && r.bottom>=m.rcMonitor.bottom; }
static void aplicar(){
  SetWindowPos(win,overlay?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
  ShowWindow(win,(minimizado||(overlay&&cheio))?SW_HIDE:SW_SHOWNOACTIVATE); }

static void tick(){
  ULONGLONG t=GetTickCount64(); static ULONGLONG verif;
  if(t-verif>500){ verif=t; bool c=ecraCheio(); if(c!=cheio||(overlay&&!c)){ cheio=c; if(!menuAtual) aplicar(); } }
  while(!teclas.empty() && t-teclas.front()>1500) teclas.pop_front();
  if(livre){ passoLivre(t); if(IsWindowVisible(win)) desenhar(); return; }
  if(t>=reacaoAte){
    if(t-ultima>30000) estado="sleep";
    else if(t-ultima<450 && !teclas.empty()) estado=teclas.size()/1.5>=(estado=="fast"?5:7)?"fast":"typing";
    else estado="idle"; }
  if(estado!=visivel){
    auto direto=[](const std::string& s){return s=="idle"||s=="typing"||s=="fast";};
    if(direto(estado)&&direto(visivel)) visivel=estado;
    else { if(t-troca>240) troca=t; if(t-troca>=120) visivel=estado; } }
  if(t>piscar+140) piscar=t+2000+rand()%3000;
  if(IsWindowVisible(win)) desenhar(); }

static HBITMAP miniatura(Bitmap* p){
  int n=(int)(44*esc); void* bits; HBITMAP bm=dib(n,n,&bits);
  Bitmap a(n,n,n*4,PixelFormat32bppPARGB,(BYTE*)bits); Graphics g(&a); g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  float k=fminf((float)n/p->GetWidth(),(float)n/p->GetHeight()), w=p->GetWidth()*k, h=p->GetHeight()*k;
  g.DrawImage(p,RectF((n-w)/2,(n-h)/2,w,h)); return bm; }
static void menu(){
  HMENU m=CreatePopupMenu(), s=CreatePopupMenu(); std::vector<HBITMAP> mini;
  
  for(int i=0;i<(int)poses.size();i++){
    AppendMenuW(s,MF_STRING|(i&&i%10==0?MF_MENUBARBREAK:0)|(i==estatico?MF_CHECKED:0),100+i,NOMES[idioma][i]);
    MENUITEMINFOW mi={sizeof mi}; mi.fMask=MIIM_BITMAP; mi.hbmpItem=miniatura(poses[i]); mini.push_back(mi.hbmpItem);
    SetMenuItemInfoW(s,100+i,FALSE,&mi); }
  AppendMenuW(m,MF_STRING,1,minimizado?TX(L"Show Qat",L"Mostrar o Qat"):TX(L"Minimize to tray",L"Minimizar para a bandeja"));
  AppendMenuW(m,MF_STRING|(overlay?MF_CHECKED:0),2,TX(L"Overlay (on top of other apps)",L"Overlay (sobre outras apps)"));
  AppendMenuW(m,MF_STRING|(estatico<0&&!livre?MF_CHECKED:0),99,TX(L"Animation",L"Animação"));
  AppendMenuW(m,MF_STRING|(livre?MF_CHECKED:0),4,TX(L"Free",L"Livre"));
  AppendMenuW(m,MF_POPUP,(UINT_PTR)s,TX(L"Static",L"Estático"));
  HMENU sk=CreatePopupMenu(), lg=CreatePopupMenu();
  const wchar_t* sn[]={L"Original",TX(L"Black",L"Preto"),TX(L"Dark Grey",L"Cinzento escuro"),TX(L"Grey",L"Cinzento"),
    TX(L"Turtle",L"Tartaruga"),L"Ana",L"Mercy",TX(L"TortoiseShell Ana",L"Tartaruga Ana"),
    TX(L"TortoiseShell Dark",L"Tartaruga escura"),TX(L"TortoiseShell Light",L"Tartaruga clara"),
    TX(L"Orange",L"Laranja"),TX(L"Raccoon",L"Guaxinim"),TX(L"Pigeon",L"Pombo")};
  for(int i=0;i<13;i++){
    AppendMenuW(sk,MF_STRING|(i==skin?MF_CHECKED:0),10+i,sn[i]);
    Bitmap* b=carregar("F"+std::to_string(i)+"_idle_00");
    MENUITEMINFOW mi={sizeof mi}; mi.fMask=MIIM_BITMAP; mi.hbmpItem=miniatura(b); mini.push_back(mi.hbmpItem); delete b;
    SetMenuItemInfoW(sk,10+i,FALSE,&mi); }
  AppendMenuW(lg,MF_STRING|(idioma==0?MF_CHECKED:0),40,L"English");
  AppendMenuW(lg,MF_STRING|(idioma==1?MF_CHECKED:0),41,L"Português");
  AppendMenuW(m,MF_POPUP,(UINT_PTR)sk,L"Skins");
  AppendMenuW(m,MF_POPUP,(UINT_PTR)lg,TX(L"Language",L"Idioma"));
  AppendMenuW(m,MF_SEPARATOR,0,0); AppendMenuW(m,MF_STRING,3,TX(L"Exit",L"Sair"));
  POINT p; GetCursorPos(&p); SetForegroundWindow(win); menuAtual=m;
  int c=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,0); menuAtual=0;
  DestroyMenu(m); for(HBITMAP b:mini) DeleteObject(b);
  if(c==1){ minimizado=!minimizado; aplicar(); }
  if(c==2){ overlay=!overlay; gravar(L"overlay",overlay); aplicar(); }
  if(c==3) DestroyWindow(win);
  if(c==4){ if(!livre){ estatico=-1; gravar(L"estatico",estatico); } modoLivre(!livre); }
  if(c>=99 && livre) modoLivre(false);
  if(c>=10&&c<23){ skin=c-10; gravar(L"skin",skin); carregarSkin(); }
  if(c==40||c==41){ idioma=c-40; gravar(L"idioma",idioma); }
  if(c>=99){ estatico=c==99?-1:c-100; gravar(L"estatico",estatico); } }

static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
  static UINT barra=RegisterWindowMessageW(L"TaskbarCreated");
  if(msg==barra) Shell_NotifyIconW(NIM_ADD,&nid);
  switch(msg){
    case WM_TIMER: tick(); return 0;
    case WM_LBUTTONDOWN: if(!livre) reagir("amor",1800); ultima=GetTickCount64(); ReleaseCapture();
      SendMessage(h,WM_NCLBUTTONDOWN,HTCAPTION,0); return 0;
    case WM_ENTERSIZEMOVE: arrasto=true; return 0;
    case WM_EXITSIZEMOVE:{ arrasto=false; RECT r; GetWindowRect(h,&r); gravar(L"x",r.left); gravar(L"y",r.top); return 0; }
    case WM_RBUTTONUP: menu(); return 0;
    case WM_APP:
      if(l==WM_RBUTTONUP) menu();
      if(l==WM_LBUTTONUP){ minimizado=false; aplicar(); SetForegroundWindow(h); }
      return 0;
    case WM_DESTROY: Shell_NotifyIconW(NIM_DELETE,&nid); PostQuitMessage(0); return 0; }
  return DefWindowProcW(h,msg,w,l); }

int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR,int){
  CreateMutexW(0,TRUE,L"QatMascote"); if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
  SetProcessDPIAware(); ULONG_PTR tk; GdiplusStartupInput in; GdiplusStartup(&tk,&in,0);
  HDC d=GetDC(0); esc=GetDeviceCaps(d,LOGPIXELSX)/96.f; ReleaseDC(0,d); W=300*esc; H=270*esc;
  overlay=ler(L"overlay",1); estatico=(int)ler(L"estatico",-1); if(estatico>=NPOSES) estatico=-1;
  skin=ler(L"skin",0)%13; idioma=ler(L"idioma",0)%2; carregarSkin();
  WNDCLASSW wc={}; wc.lpfnWndProc=proc; wc.hInstance=hi; wc.lpszClassName=L"Qat"; wc.hCursor=LoadCursor(0,IDC_HAND); RegisterClassW(&wc);
  RECT a; SystemParametersInfo(SPI_GETWORKAREA,0,&a,0);
  POINT p={(LONG)(int)ler(L"x",a.right-W),(LONG)(int)ler(L"y",a.bottom-H)};
  if(!MonitorFromPoint({p.x+W/2,p.y+H/2},MONITOR_DEFAULTTONULL)) p={a.right-W,a.bottom-H};
  win=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW,L"Qat",L"Qat",WS_POPUP,p.x,p.y,W,H,0,0,hi,0);
  nid.cbSize=sizeof nid; nid.hWnd=win; nid.uID=1; nid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP; nid.uCallbackMessage=WM_APP;
  nid.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1)); lstrcpyW(nid.szTip,L"Qat 1.0.0"); Shell_NotifyIconW(NIM_ADD,&nid);
  ultima=GetTickCount64(); piscar=ultima+2000;
  SetWindowsHookExW(WH_KEYBOARD_LL,teclado,hi,0); SetWindowsHookExW(WH_MOUSE_LL,rato,hi,0);
  livre=ler(L"livre",0); if(livre) estatico=-1;
  troca=ultima; desenhar(); aplicar(); SetTimer(win,1,16,0);
  MSG m; while(GetMessage(&m,0,0,0)){ TranslateMessage(&m); DispatchMessage(&m); }
  return 0; }
