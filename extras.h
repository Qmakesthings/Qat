// Extras v1.2.1: choro, zangado a escrever, abraço e modo música
static void reagir(const char*,int);
// esta interface não vem completa no MinGW
struct Medidor : public IUnknown { virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*)=0; };
static const GUID IID_Medidor={0xC02216F6,0x8C67,0x4B5B,{0x9D,0x00,0xD0,0x08,0xE7,0x3E,0x00,0x64}};
static bool musica=false, ouvindo=false, bravo=false;
static int apagadas=0, humor=1, batidas=0; static ULONGLONG apagarDesde=0, ultApagar=0, choroLivre=0, ultSom=0, ultBatida=0, humorDesde=0;

static void teclaApagar(int k,bool repetida){
  ULONGLONG t=GetTickCount64(); bool ctrl=premida[VK_LCONTROL]||premida[VK_RCONTROL], chora=false;
  if(k==VK_BACK){
    if(!repetida){ if(t-ultApagar>2000) apagadas=0; apagadas++; apagarDesde=t; ultApagar=t; if(apagadas>=5) chora=true; }
    else { ultApagar=t; if(t-apagarDesde>=1000) chora=true; }
    if(ctrl) chora=true; }
  else if(k==VK_DELETE){ if(ctrl) chora=true; }
  else if(k!=VK_LCONTROL&&k!=VK_RCONTROL&&k!=VK_LSHIFT&&k!=VK_RSHIFT) apagadas=0;
  if(chora && !livre && estatico<0 && t>=choroLivre){ reagir("choro",2000); choroLivre=t+20000; apagadas=0; } }

static float volume(ULONGLONG t){
  static Medidor* med=0; static ULONGLONG obtido=0;
  if(t-obtido>5000){ obtido=t; if(med){ med->Release(); med=0; }   // o dispositivo de som pode mudar
    IMMDeviceEnumerator* e=0; IMMDevice* d=0;
    if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),0,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),(void**)&e))){
      if(SUCCEEDED(e->GetDefaultAudioEndpoint(eRender,eMultimedia,&d))){ d->Activate(IID_Medidor,CLSCTX_ALL,0,(void**)&med); d->Release(); }
      e->Release(); } }
  float v=0; if(med && FAILED(med->GetPeakValue(&v))) v=0; return v; }

static void ouvir(ULONGLONG t){
  static float curta=0, lenta=0, teto=.05f;
  if(!musica){ ouvindo=false; return; }
  float v=volume(t); if(v>.01f) ultSom=t; ouvindo=ultSom && t-ultSom<1500;
  static std::deque<ULONGLONG> recentes;     // batidas dos últimos 2,5 s
  if(v>curta*1.1f+.01f && t-ultBatida>220){ ultBatida=t; batidas++; recentes.push_back(t); }
  while(!recentes.empty() && t-recentes.front()>2500) recentes.pop_front();
  bool animada=recentes.size()>=3;
  curta+=(v-curta)*.08f; lenta+=(v-lenta)*.008f; teto=fmaxf(.03f,fmaxf(teto*.998f,lenta));
  if(t-humorDesde>2500 || (humor==0 && animada && t-humorDesde>600)){ static int n=0; float r=lenta/teto;
    int novo=(++n%6==0)?3:(!animada && r<.6f)?0:r>.75f?2:1;      // 0 calmo, 1 normal, 2 forte, 3 acenar
    if(novo!=humor){ humor=novo; troca=t; } humorDesde=t; } }

// desenho especial do modo música: devolve a animação a usar
static std::string passoMusica(ULONGLONG t,int& quadro,double& angulo,double& salto,int& espelho){
  double s=t/1000.0, b=fmax(0.0,1-(t-ultBatida)/220.0); quadro=0; angulo=0; salto=0; espelho=1;
  if(humor==0){ angulo=6*sin(s*2.2); salto=6*b; return "blink"; }
  if(humor==3){ espelho=(int)(s*2)%2?1:-1; salto=8*b; return "danca"; }
  salto=(humor==2?22:11)*sin(3.14159*b);
  if(humor==2) return "brilho";
  if(b>0){ quadro=batidas%2?0:2; return "fast"; }
  return "feliz"; }

static void marcaZanga(Graphics& g,double s){      // símbolo vermelho na cabeça
  GraphicsState st=g.Save(); g.TranslateTransform(40,-182); float k=1+.12f*sin(s*14); g.ScaleTransform(k,k);
  Pen fora(Color(255,255,255),9), dentro(Color(225,30,60),5);
  fora.SetStartCap(LineCapRound); fora.SetEndCap(LineCapRound); dentro.SetStartCap(LineCapRound); dentro.SetEndCap(LineCapRound);
  for(Pen* p:{&fora,&dentro}){ g.DrawArc(p,-23,-23,20,20,0,90); g.DrawArc(p,3,-23,20,20,90,90); g.DrawArc(p,3,3,20,20,180,90); g.DrawArc(p,-23,3,20,20,270,90); }
  g.Restore(st); }
