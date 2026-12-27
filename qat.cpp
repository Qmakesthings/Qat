#include <windows.h>
#include <windowsx.h>
#include <cstdint>
#include <cwchar>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <atomic>
#include <cstdio>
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
static int estatico=-1, idioma=0;   // idioma: 0 inglês, 1 português
static const wchar_t* TX(const wchar_t* en,const wchar_t* pt){ return idioma?pt:en; } static float esc=1;
static std::deque<ULONGLONG> teclas; static ULONGLONG ultima, troca, reacaoAte, piscar;
static std::string estado="idle", visivel="idle";
static int W,H,tam=100; static bool travado=false;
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

static HBITMAP dib(int w,int h,void** bits){
  BITMAPINFO b={{sizeof(BITMAPINFOHEADER),w,-h,1,32}}; return CreateDIBSection(0,&b,DIB_RGB_COLORS,bits,0,0); }

#include "extras.h"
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
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic); g.ScaleTransform(esc*tam/100,esc*tam/100);
    if(estatico>=0){ Bitmap* p=poses[estatico]; int w=p->GetWidth(),h=p->GetHeight();
      float k=fminf(1.f,fminf(290.f/w,260.f/h));
      g.DrawImage(p,RectF(150-w*k/2,264-h*k,w*k,h*k)); }
    else if(livre) desenharLivre(g,t);
    else { std::string n=visivel; if(n=="idle" && t>=piscar) n="blink";
      double s=t/1000.0, angulo=0, salto=0; int quadro=-1, espelho=1;
      if(n=="musica") n=passoMusica(t,quadro,angulo,salto,espelho);
      if(n=="abraco") salto=14*fabs(sin(s*6));
      int fps=n=="typing"?18:n=="fast"?(bravo?40:28):1; Anim& a=anim[n];
      int i=quadro>=0?quadro%a.size():(int)fmod(s*fps,a.size());
      if(n=="sleep"){ int v[]={0,1,2,3,2,1}; i=v[(int)fmod(s*1.5,6)]; }
      double u=(t-troca)/240.0, sq=(u>=0&&u<1)?.09*sin(3.14159*u):0;
      double rs=.012*sin(s*(visivel=="sleep"?1.6:2.6));
      GraphicsState st=g.Save(); g.TranslateTransform(150,264-salto); g.RotateTransform(angulo); g.ScaleTransform(espelho*(1+sq*.6-rs*.4),1+rs-sq);
      g.DrawImage(a[i],RectF(-150,-244,300,250));
      if(visivel=="fast" && bravo) marcaZanga(g,s);
      g.Restore(st);
      if(visivel=="sleep" || ouvindo){ FontFamily ff(L"Segoe UI Symbol"); Font f(&ff,24,FontStyleBold,UnitPixel);
        bool dorme=visivel=="sleep";
        for(int j=0;j<3;j++){ double q=fmod(s*.4+j/3.0,1.0);
          SolidBrush br(Color((BYTE)(255*sin(3.14159*q)),dorme?50:124,dorme?70:92,dorme?180:220));
          g.DrawString(dorme?L"z":(j%2?L"\u266B":L"\u266A"),-1,&f,PointF((dorme?210:j==1?40:225)+q*(j==1&&!dorme?-30:40),95-q*70),&br); } } } }
  POINT z={0,0}; SIZE sz={W,H}; BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  UpdateLayeredWindow(win,tela,0,&sz,dc,&z,0,&bf,ULW_ALPHA);
  SelectObject(dc,old); DeleteObject(bm); DeleteDC(dc); ReleaseDC(0,tela); }

static void reagir(const char* n,int ms){ estado=n; reacaoAte=GetTickCount64()+ms; }
static void atividade(bool tecla){
  ULONGLONG t=GetTickCount64();
  if(t<reacaoAte && (estado=="choro"||estado=="abraco")){} else if(visivel=="sleep") reagir("surpresa",900); else if(!tecla && teclas.empty()) reagir("feliz",600);
  if(tecla) teclas.push_back(t); ultima=t; }
static LRESULT CALLBACK teclado(int c,WPARAM w,LPARAM l){
  if(c==0){ BYTE k=((KBDLLHOOKSTRUCT*)l)->vkCode; bool desce=w==WM_KEYDOWN||w==WM_SYSKEYDOWN;
    if(desce){ bool rep=premida[k]; if(!rep) atividade(true); teclaApagar(k,rep); } premida[k]=desce; }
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

#include "skins.h"
#include "update.h"
static void tick(){
  ULONGLONG t=GetTickCount64(); static ULONGLONG verif;
  if(t-verif>500){ verif=t; bool c=ecraCheio(); if(c!=cheio||(overlay&&!c)){ cheio=c; if(!menuAtual) aplicar(); } }
  while(!teclas.empty() && t-teclas.front()>1500) teclas.pop_front();
  if(pendente&&!cheio&&!menuAtual&&!dlg){ pendente=false; janelaAtualizar(false); mostrar(HA_NOVA); }
  if(livre){ passoLivre(t); if(IsWindowVisible(win)) desenhar(); return; }
  if(t>=reacaoAte){
    if(t-ultima>30000) estado="sleep";
    else if(t-ultima<450 && !teclas.empty()) estado=teclas.size()/1.5>=(estado=="fast"?5:7)?"fast":"typing";
    else estado="idle"; }
  ouvir(t);
  if(t>=reacaoAte && ouvindo && !livre && (estado=="idle"||estado=="sleep")) estado="musica";
  double ritmo=teclas.size()/1.5; bravo=estado=="fast" && ritmo>=(bravo?8:10);
  if(estado!=visivel){
    auto direto=[](const std::string& s){return s=="idle"||s=="typing"||s=="fast";};
    if(direto(estado)&&direto(visivel)) visivel=estado;
    else { if(t-troca>240) troca=t; if(t-troca>=120) visivel=estado; } }
  if(pendente&&!cheio&&!menuAtual&&!dlg){ pendente=false; janelaAtualizar(false); mostrar(HA_NOVA); }
  if(t>piscar+140) piscar=t+2000+rand()%3000;
  if(IsWindowVisible(win)) desenhar(); }

static void mudarTamanho(int pct){
  RECT r,a; GetWindowRect(win,&r); SystemParametersInfo(SPI_GETWORKAREA,0,&a,0);
  int nw=300*esc*pct/100, nh=270*esc*pct/100, dx=(W-nw)/2, dy=H-nh;   // mantém o centro e a base
  gravar(L"x",(int)ler(L"x",a.right-W)+dx); gravar(L"y",(int)ler(L"y",a.bottom-H)+dy);
  W=nw; H=nh; tam=pct; gravar(L"tamanho",tam);
  SetWindowPos(win,0,r.left+dx,r.top+dy,W,H,SWP_NOZORDER|SWP_NOACTIVATE); desenhar(); }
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
  AppendMenuW(m,MF_STRING|(musica?MF_CHECKED:0),9,TX(L"Music mode",L"Modo música"));
  AppendMenuW(m,MF_STRING|(livre?MF_CHECKED:0),4,TX(L"Free",L"Livre"));
  AppendMenuW(m,MF_POPUP,(UINT_PTR)s,TX(L"Static",L"Estático"));
  HMENU lg=CreatePopupMenu();
  AppendMenuW(lg,MF_STRING|(idioma==0?MF_CHECKED:0),40,L"English");
  AppendMenuW(lg,MF_STRING|(idioma==1?MF_CHECKED:0),41,L"Português");
  AppendMenuW(m,MF_STRING,7,L"Skins...");
  AppendMenuW(m,MF_STRING|(noArranque()?MF_CHECKED:0),8,TX(L"Start with Windows",L"Iniciar com o Windows"));
  AppendMenuW(m,MF_POPUP,(UINT_PTR)lg,TX(L"Language",L"Idioma"));
  HMENU tm=CreatePopupMenu(); const wchar_t* pc[]={L"100%",L"75%",L"50%"};
  for(int i=0;i<3;i++) AppendMenuW(tm,MF_STRING|(tam==100-25*i?MF_CHECKED:0),50+i,pc[i]);
  AppendMenuW(m,MF_POPUP,(UINT_PTR)tm,TX(L"Size",L"Tamanho"));
  AppendMenuW(m,MF_STRING|(travado?MF_CHECKED:0),6,TX(L"Lock position",L"Bloquear posição"));
  AppendMenuW(m,MF_STRING,5,TX(L"Update",L"Atualizar"));
  AppendMenuW(m,MF_SEPARATOR,0,0); AppendMenuW(m,MF_STRING|MF_GRAYED,0,L"Qat v" VERSAO);
  AppendMenuW(m,MF_STRING,3,TX(L"Exit",L"Sair"));
  POINT p; GetCursorPos(&p); SetForegroundWindow(win); menuAtual=m;
  int c=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,0); menuAtual=0;
  DestroyMenu(m); for(HBITMAP b:mini) DeleteObject(b);
  if(c==1){ minimizado=!minimizado; aplicar(); }
  if(c==2){ overlay=!overlay; gravar(L"overlay",overlay); aplicar(); }
  if(c==3) DestroyWindow(win);
  if(c==5) janelaAtualizar();
  if(c==6){ travado=!travado; gravar(L"travado",travado); }
  if(c>=50&&c<=52) mudarTamanho(100-25*(c-50));
  if(c==4){ if(!livre){ estatico=-1; gravar(L"estatico",estatico); } modoLivre(!livre); }
  if(c>=99 && livre) modoLivre(false);
  if(c==7) janelaSkins();
  if(c==9){ musica=!musica; gravar(L"musica",musica); if(musica){ estatico=-1; gravar(L"estatico",estatico); if(livre) modoLivre(false); } }
  if(c==8) arranque(!noArranque());
  if(c==40||c==41){ idioma=c-40; gravar(L"idioma",idioma); }
  if(c>=99){ estatico=c==99?-1:c-100; gravar(L"estatico",estatico); } }

static POINT inicioArrasto;
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
  static UINT barra=RegisterWindowMessageW(L"TaskbarCreated");
  if(msg==barra) Shell_NotifyIconW(NIM_ADD,&nid);
  switch(msg){
    case WM_UPD: terminou((Job*)l); return 0;
    case WM_TIMER: tick(); return 0;
    case WM_LBUTTONDOWN:{ static std::deque<ULONGLONG> cliques; ULONGLONG t=GetTickCount64(); ultima=t;
      cliques.push_back(t); while(t-cliques.front()>2500) cliques.pop_front();
      if(!livre){ if(cliques.size()>=5){ reagir("abraco",3000); cliques.clear(); } else if(!(estado=="abraco"&&t<reacaoAte)) reagir("amor",1800); }
      GetCursorPos(&inicioArrasto); SetCapture(h); return 0; }
    case WM_MOUSEMOVE:{ POINT p; GetCursorPos(&p);
      if(!travado && GetCapture()==h && (abs(p.x-inicioArrasto.x)>4||abs(p.y-inicioArrasto.y)>4)){ ReleaseCapture(); SendMessage(h,WM_NCLBUTTONDOWN,HTCAPTION,0); }
      return 0; }
    case WM_LBUTTONUP: if(GetCapture()==h) ReleaseCapture(); return 0;
    case WM_ENTERSIZEMOVE: arrasto=true; return 0;
    case WM_EXITSIZEMOVE:{ arrasto=false; RECT r; GetWindowRect(h,&r); gravar(L"x",r.left); gravar(L"y",r.top); return 0; }
    case WM_RBUTTONUP: menu(); return 0;
    case WM_APP:
      if(l==WM_RBUTTONUP) menu();
      if(l==WM_LBUTTONUP){ minimizado=false; aplicar(); SetForegroundWindow(h); }
      return 0;
    case WM_DESTROY: Shell_NotifyIconW(NIM_DELETE,&nid); PostQuitMessage(0); return 0; }
  return DefWindowProcW(h,msg,w,l); }

int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR args,int){
  // depois de atualizar, espera que a versão anterior feche
  for(int i=0;;i++){ HANDLE mx=CreateMutexW(0,TRUE,L"QatMascote");
    if(GetLastError()!=ERROR_ALREADY_EXISTS) break;
    CloseHandle(mx); if(!strstr(args,"--atualizado") || i>100) return 0; Sleep(100); }
  DeleteFileW((exeAtual()+L".old").c_str());
  SetProcessDPIAware(); ULONG_PTR tk; GdiplusStartupInput in; GdiplusStartup(&tk,&in,0);
  HDC d=GetDC(0); esc=GetDeviceCaps(d,LOGPIXELSX)/96.f; ReleaseDC(0,d); tam=ler(L"tamanho",100); if(tam!=75&&tam!=50) tam=100;
  travado=ler(L"travado",0); musica=ler(L"musica",0); CoInitialize(0); W=300*esc*tam/100; H=270*esc*tam/100;
  overlay=ler(L"overlay",1); estatico=(int)ler(L"estatico",-1); if(estatico>=NPOSES) estatico=-1;
   idioma=ler(L"idioma",0)%2; lista=lerLista(lerFicheiro(pasta()+L"skins.txt"));
  favs=lerTexto(L"f"); if(favs.empty()) favs=";";
  skinId=lerTexto(L"s");
  if(skinId.empty()){ const char* antigas[]={"original","black","darkgrey","grey","Turtle","Ana","Mercy","TortoiseShell_Ana","TortoiseShell_Dark","TortoiseShell_Light","Orange","Raccoon","Pigeon","Viki"};
    skinId=antigas[ler(L"skin",0)%14]; gravarTexto("skinid",skinId); }
  carregarSkin(); if(noArranque()) arranque(true);
  WNDCLASSW wc={}; wc.lpfnWndProc=proc; wc.hInstance=hi; wc.lpszClassName=L"Qat"; wc.hCursor=LoadCursor(0,IDC_HAND); RegisterClassW(&wc);
  RECT a; SystemParametersInfo(SPI_GETWORKAREA,0,&a,0);
  POINT p={(LONG)(int)ler(L"x",a.right-W),(LONG)(int)ler(L"y",a.bottom-H)};
  if(!MonitorFromPoint({p.x+W/2,p.y+H/2},MONITOR_DEFAULTTONULL)) p={a.right-W,a.bottom-H};
  win=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW,L"Qat",L"Qat",WS_POPUP,p.x,p.y,W,H,0,0,hi,0);
  nid.cbSize=sizeof nid; nid.hWnd=win; nid.uID=1; nid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP; nid.uCallbackMessage=WM_APP;
  nid.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1)); lstrcpyW(nid.szTip,L"Qat " VERSAO); Shell_NotifyIconW(NIM_ADD,&nid);
  ultima=GetTickCount64(); piscar=ultima+2000;
  SetWindowsHookExW(WH_KEYBOARD_LL,teclado,hi,0); SetWindowsHookExW(WH_MOUSE_LL,rato,hi,0);
  livre=ler(L"livre",0); if(livre) estatico=-1;
  troca=ultima; desenhar(); aplicar(); SetTimer(win,1,16,0);
  autoBaixar=strstr(args,"--atualizado")!=0; iniciar(false,true);
  MSG m; while(GetMessage(&m,0,0,0)){ if(dlg && IsDialogMessageW(dlg,&m)) continue; if(js && m.message==WM_MOUSEWHEEL) m.hwnd=js; TranslateMessage(&m); DispatchMessage(&m); }
  return 0; }
