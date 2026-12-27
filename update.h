// Atualizador: procura a última release no GitHub, descarrega, verifica e troca o .exe
#define VERSAO "1.2.1"
#define WM_UPD (WM_APP+1)
enum { PROCURAR, HA_NOVA, DESCARREGAR, PRONTO, EM_DIA, ERRO_REDE, SEM_RELEASE, ERRO_FICHEIRO };
struct Job{ std::atomic<bool> cancelar{false}; int resultado=ERRO_REDE; bool baixar=false;
  std::string versao,url,sha; std::wstring destino; bool appNova=false, silencioso=false, falhou=false; std::vector<Skin> todas, faltam; };
static HWND dlg=0, texto=0, bt1=0, bt2=0; static Job* job=0; static int fase=PROCURAR;
static std::string info_versao, info_url, info_sha; static bool info_app=false, pendente=false, autoBaixar=false; static std::vector<Skin> info_faltam;
#define RAW L"https://raw.githubusercontent.com/Qmakesthings/Qat/main/packs/"

static std::wstring exeAtual(){ wchar_t p[32768]; GetModuleFileNameW(0,p,32768); return p; }

static int pedir(const std::wstring& url, std::string& corpo, Job* j){
  URL_COMPONENTS u={sizeof u}; wchar_t host[256], caminho[2048];
  u.lpszHostName=host; u.dwHostNameLength=256; u.lpszUrlPath=caminho; u.dwUrlPathLength=2048;
  if(!WinHttpCrackUrl(url.c_str(),0,0,&u)) return 0;
  HINTERNET s=WinHttpOpen(L"Qat-Updater",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,0,0,0), c=0, r=0; DWORD estado=0, t=4; bool ok=false;
  if(s){ WinHttpSetTimeouts(s,10000,10000,15000,15000); c=WinHttpConnect(s,host,u.nPort,0); }
  if(c) r=WinHttpOpenRequest(c,L"GET",caminho,0,0,0,WINHTTP_FLAG_SECURE);
  if(r && WinHttpSendRequest(r,0,0,0,0,0,0) && WinHttpReceiveResponse(r,0)){
    WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,0,&estado,&t,0);
    char buf[32768]; DWORD n=0;
    while(!j->cancelar && (ok=WinHttpReadData(r,buf,sizeof buf,&n)) && n){ corpo.append(buf,n); if(corpo.size()>200u<<20){ ok=false; break; } } }
  if(r) WinHttpCloseHandle(r); if(c) WinHttpCloseHandle(c); if(s) WinHttpCloseHandle(s);
  return ok?estado:0; }

static std::string valor(const std::string& j,const char* chave,size_t& pos){
  size_t p=j.find(std::string("\"")+chave+"\"",pos); if(p==std::string::npos){ pos=p; return ""; }
  p+=strlen(chave)+2; while(p<j.size() && (j[p]==':'||j[p]==' ')) p++;
  pos=p; if(j[p]!='"') return "";
  size_t f=j.find('"',p+1); if(f==std::string::npos) return ""; pos=f+1; return j.substr(p+1,f-p-1); }

static std::string sha256(const std::string& d){
  BCRYPT_ALG_HANDLE a; BYTE h[32]={0}; char hex[65]={0};
  if(BCryptOpenAlgorithmProvider(&a,BCRYPT_SHA256_ALGORITHM,0,0)) return "";
  BCryptHash(a,0,0,(PUCHAR)d.data(),d.size(),h,32); BCryptCloseAlgorithmProvider(a,0);
  for(int i=0;i<32;i++) sprintf(hex+2*i,"%02x",h[i]); return hex; }

static bool maisRecente(const std::string& v){
  int a[3]={0},b[3]={0}; const char* p=v.c_str(); if(*p=='v'||*p=='V') p++;
  if(sscanf(p,"%d.%d.%d",a,a+1,a+2)<1) return false; sscanf(VERSAO,"%d.%d.%d",b,b+1,b+2);
  for(int i=0;i<3;i++) if(a[i]!=b[i]) return a[i]>b[i]; return false; }

static DWORD WINAPI trabalhar(void* arg){
  Job* j=(Job*)arg; std::string corpo;
  if(!j->baixar){
    int e=pedir(L"https://api.github.com/repos/Qmakesthings/Qat/releases/latest",corpo,j);
    if(e==200){ size_t p=0; j->versao=valor(corpo,"tag_name",p);
      if(maisRecente(j->versao)){ p=0;
        while(p!=std::string::npos){ if(valor(corpo,"name",p)!="Qat.exe") continue;
          size_t q=p; j->sha=valor(corpo,"digest",q); q=p; j->url=valor(corpo,"browser_download_url",q);
          j->appNova=j->url.rfind("https://github.com/Qmakesthings/Qat/releases/download/",0)==0; break; } } }
    std::string txt; int m=pedir(RAW L"skins.txt",txt,j);
    if(m==200){ j->todas=lerLista(txt); gravarFicheiro(pasta()+L"skins.txt",txt);
      for(auto& s:j->todas){ std::string d=lerFicheiro(caminho(s.id)); if(d.empty()||sha256(d)!=s.sha) j->faltam.push_back(s); } }
    if(j->appNova||!j->faltam.empty()) j->resultado=HA_NOVA;
    else j->resultado=(e==200||e==404)&&(m==200||m==404)?EM_DIA:ERRO_REDE; }
  else {
    j->resultado=PRONTO;
    for(auto& s:j->faltam){ std::string d;
      if(j->cancelar) break;
      if(pedir(RAW+largo(s.id)+L".qskin",d,j)!=200||sha256(d)!=s.sha||!gravarFicheiro(caminho(s.id),d)) j->falhou=true; }
    if(j->appNova){ corpo.clear(); int e=pedir(largo(j->url),corpo,j);
      bool valido=e==200&&corpo.size()>500000&&corpo.compare(0,2,"MZ")==0&&(j->sha.empty()||j->sha=="sha256:"+sha256(corpo));
      if(!valido) j->resultado=ERRO_REDE;
      else if(!gravarFicheiro(j->destino+L".new",corpo)) j->resultado=ERRO_FICHEIRO; }
    else if(j->falhou) j->resultado=ERRO_REDE; }
  if(!PostMessageW(win,WM_UPD,0,(LPARAM)j)) delete j;
  return 0; }

static void mostrar(int f){
  fase=f; std::wstring m, a, b=TX(L"Close",L"Fechar");
  switch(f){
    case PROCURAR: m=TX(L"Checking for updates...",L"A procurar atualizações..."); b=TX(L"Cancel",L"Cancelar"); break;
    case HA_NOVA: m=TX(L"Updates available: ",L"Há atualizações: ");
      if(info_app) m+=std::wstring(TX(L"app changes",L"mudanças na app"))+L" ("+largo(info_versao)+L")";
      if(!info_faltam.empty()){ if(info_app) m+=TX(L" and ",L" e "); m+=L"skins"; }
      a=TX(L"Update",L"Atualizar"); b=TX(L"Keep current",L"Continuar assim"); break;
    case DESCARREGAR: m=TX(L"Downloading...",L"A descarregar..."); b=TX(L"Cancel",L"Cancelar"); break;
    case PRONTO: if(info_app){ m=TX(L"Update complete. Reopen Qat to use the new version.",L"Atualização concluída. Reabre o Qat para usar a nova versão."); a=TX(L"Reopen Qat",L"Reabrir o Qat"); b=TX(L"Later",L"Mais tarde"); }
      else m=TX(L"Skins updated. They are ready to use.",L"Skins atualizadas. Já as podes usar."); break;
    case EM_DIA: m=std::wstring(TX(L"Qat is up to date.",L"O Qat está atualizado."))+L" (v" VERSAO L")"; break;
    case ERRO_FICHEIRO: m=TX(L"Couldn't replace the app. Move Qat.exe to a folder such as Documents and try again.",L"Não foi possível substituir a app. Põe o Qat.exe numa pasta como Documentos e tenta de novo."); break;
    default: m=TX(L"Couldn't check or download. Check your internet and try again later.",L"Não foi possível procurar ou descarregar. Verifica a internet e tenta mais tarde."); }
  SetWindowTextW(texto,m.c_str()); SetWindowTextW(bt1,a.c_str()); SetWindowTextW(bt2,b.c_str());
  ShowWindow(bt1,a.empty()?SW_HIDE:SW_SHOW); }

static void iniciar(bool baixar,bool silencioso=false){
  Job* j=new Job; j->baixar=baixar; j->silencioso=silencioso; j->url=info_url; j->sha=info_sha; j->destino=exeAtual();
  if(baixar){ j->appNova=info_app; j->faltam=info_faltam; }
  if(!silencioso){ job=j; mostrar(baixar?DESCARREGAR:PROCURAR); }
  HANDLE h=CreateThread(0,0,trabalhar,j,0,0);
  if(h) CloseHandle(h); else { delete j; job=0; } }

static void janelaAtualizar(bool procurar=true);
static void terminou(Job* j){
  bool meu=j==job&&dlg;
  if(!j->baixar && !j->todas.empty()) lista=j->todas;
  if(j->baixar) skinsMudaram(); else if(js) filtrar();
  if(!j->baixar && (meu||j->silencioso)){ info_app=j->appNova; info_faltam=j->faltam; info_versao=j->versao; info_url=j->url; info_sha=j->sha; }
  if(j->silencioso && j->resultado==HA_NOVA){
    if(autoBaixar&&!j->appNova){ janelaAtualizar(false); iniciar(true); } else pendente=true; }
  if(meu){ job=0; int r=j->resultado;
    if(r==PRONTO && j->appNova){
      std::wstring e=j->destino, velho=e+L".old", novo=e+L".new"; DeleteFileW(velho.c_str());
      if(!MoveFileW(e.c_str(),velho.c_str())) r=ERRO_FICHEIRO;
      else if(!MoveFileW(novo.c_str(),e.c_str())){ MoveFileW(velho.c_str(),e.c_str()); r=ERRO_FICHEIRO; } }
    mostrar(r); }
  delete j; }

static void reabrir(){
  std::wstring e=exeAtual(), cmd=L"\""+e+L"\" --atualizado";
  STARTUPINFOW si={sizeof si}; PROCESS_INFORMATION pi;
  if(CreateProcessW(e.c_str(),&cmd[0],0,0,FALSE,0,0,0,&si,&pi)){ CloseHandle(pi.hThread); CloseHandle(pi.hProcess); DestroyWindow(win); } }

static LRESULT CALLBACK procDlg(HWND h,UINT msg,WPARAM w,LPARAM l){
  if(msg==WM_COMMAND){ int id=LOWORD(w);
    if(id==1 && fase==HA_NOVA) iniciar(true); else if(id==1 && fase==PRONTO) reabrir(); else if(id==2) DestroyWindow(h);
    return 0; }
  if(msg==WM_CLOSE){ DestroyWindow(h); return 0; }
  if(msg==WM_DESTROY){ if(job) job->cancelar=true; job=0; dlg=0; return 0; }
  return DefWindowProcW(h,msg,w,l); }

static void janelaAtualizar(bool procurar){
  if(dlg){ SetForegroundWindow(dlg); return; }
  HINSTANCE hi=GetModuleHandle(0);
  WNDCLASSW wc={}; wc.lpfnWndProc=procDlg; wc.hInstance=hi; wc.lpszClassName=L"QatUpdate";
  wc.hCursor=LoadCursor(0,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1); wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
  auto s=[](int v){ return (int)(v*esc); };
  RECT r={0,0,s(420),s(140)}; DWORD est=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU; AdjustWindowRect(&r,est,FALSE);
  int w=r.right-r.left, a=r.bottom-r.top;
  dlg=CreateWindowExW(WS_EX_TOPMOST,L"QatUpdate",TX(L"Qat - Update",L"Qat - Atualizar"),est,
    (GetSystemMetrics(SM_CXSCREEN)-w)/2,(GetSystemMetrics(SM_CYSCREEN)-a)/2,w,a,0,0,hi,0);
  texto=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_CENTER,s(20),s(28),s(380),s(56),dlg,0,hi,0);
  bt1=CreateWindowW(L"BUTTON",L"",WS_CHILD|WS_TABSTOP,s(150),s(96),s(120),s(30),dlg,(HMENU)1,hi,0);
  bt2=CreateWindowW(L"BUTTON",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP,s(280),s(96),s(130),s(30),dlg,(HMENU)2,hi,0);
  NONCLIENTMETRICSW n={sizeof n}; SystemParametersInfoW(SPI_GETNONCLIENTMETRICS,sizeof n,&n,0);
  static HFONT fonte=CreateFontIndirectW(&n.lfMessageFont);
  for(HWND c:{texto,bt1,bt2}) SendMessageW(c,WM_SETFONT,(WPARAM)fonte,TRUE);
  ShowWindow(dlg,SW_SHOW); SetForegroundWindow(dlg); if(procurar) iniciar(false); }
