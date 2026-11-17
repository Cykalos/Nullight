#include "capture.h"
#include "output.h"
#include "editors.h"
#include "ui.h"
#include "pacing.h"
#include "version.h"
#include "overlay.h"
#include "telemetry.h"
#include "markers.h"
#include "image.h"
#include "effects.h"
#include "effects_editor.h"
#include <shellapi.h>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>

using namespace std::chrono;
namespace {
std::wstring wide(const std::string& s) {
    int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),int(s.size()),nullptr,0);
    std::wstring w(n,0); MultiByteToWideChar(CP_UTF8,0,s.c_str(),int(s.size()),w.data(),n);return w;
}
std::filesystem::path directory() { wchar_t path[32768]{};GetModuleFileNameW(nullptr,path,32768);return std::filesystem::path(path).parent_path(); }
struct Snapshot {
    std::wstring capture=L"Capture arretee",output=L"Sortie arretee";
    uint64_t frames=0,sends=0,reconnects=0,desktopFrames=0;
    double captureMs=0;
    std::vector<nl::Color> colors;
    std::vector<nl::Color> capturedColors;
    std::vector<nl::Color> capturedTarget;
    nl::Zone content{0,0,1,1}; // Picture inside the detected black bars.
};
// Engine modes: 0 screen capture, 1-7 LED test patterns, 8 fixed color, 9 effect.
constexpr int fixedColorMode=8,effectMode=9;
bool patternMode(int mode){return mode>=1&&mode<=7;}
bool lightingMode(int mode){return mode>=fixedColorMode;}
// Color settings per mode: test patterns stay raw; lighting keeps the LED profile and
// gains (a chosen white must look white) but not the screen-only adjustments.
void neutralizeForMode(nl::Config& c,int mode){
    if(mode==0)return;
    c.contrastStrength=0;c.whiteCompensation=0;c.vibrance=0;
    if(patternMode(mode))c.ledProfile=0;
}
class Engine {
    std::jthread captureThread_,outputThread_;
    std::mutex mutex_;

    nl::Effect effect_;
    Snapshot state_;
    std::vector<nl::Color> target_;
    bool hasTarget_=false;
    std::atomic<bool> outputReady_{false};
    std::atomic<bool> blackoutRequested_{true};
public:
    ~Engine(){stop();}
    bool running()const{return captureThread_.joinable();}
    void stop(bool extinguish=true) {
        blackoutRequested_=extinguish;
        captureThread_.request_stop();outputThread_.request_stop();
        if(captureThread_.joinable()) captureThread_.join();
        if(outputThread_.joinable()) outputThread_.join();
    }
    std::pair<uint64_t,uint64_t> revisions(){std::lock_guard lock(mutex_);return {state_.frames,state_.sends};}
    Snapshot snapshot(){std::lock_guard lock(mutex_);return state_;}
    // Effect shown in the lighting modes; may change while running (live editing).
    void setEffect(const nl::Effect& effect){effect.validate();std::lock_guard lock(mutex_);effect_=effect;}
    void start(nl::Config c,int mode) {
        stop(false);c.validate();
        // Open before starting any capture. A wrong or busy port must cost no GPU/CPU loop.
        // A missing port or a bad setting stops here. A port whose driver does not
        // answer starts anyway: the output worker retries until the controller is back.
        std::unique_ptr<nl::Output> initialOutput;std::wstring unavailable;
        try{initialOutput=std::make_unique<nl::Output>(c);}
        catch(const nl::OutputUnavailable& e){unavailable=wide(e.what())+L" | nouvel essai dans 5 s";}
        outputReady_=initialOutput!=nullptr;
        const double cadence=std::min(double(c.captureFps),c.protocol==2?std::min(double(c.fps),nl::serialMaxFps(c.count(),c.baud)*.8):double(c.fps));
        { std::lock_guard lock(mutex_);state_={};target_.assign(c.count(),{});hasTarget_=false;if(!unavailable.empty()){state_.output=unavailable;state_.reconnects=1;} }
        captureThread_=std::jthread([this,c,mode,cadence](std::stop_token stop){
            SetThreadDescription(GetCurrentThread(),L"Nullight capture");
            SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
            std::unique_ptr<nl::Capture> capture;
            std::vector<nl::Color> colors(c.count());
            std::vector<nl::Color> rawColors(c.count());
            auto retry=steady_clock::now(),next=retry;const auto started=retry;
            nl::NaturalContrast contrast;auto lastColorTime=retry;
            nl::Pacer pacer;
            const auto period=duration_cast<steady_clock::duration>(duration<double>(1.0/cadence));
            // GPU reduction normally finishes within a millisecond or two. Reading it back
            // shortly after submission removes up to one full capture period of latency.
            const auto readback=std::min<steady_clock::duration>(milliseconds(4),period/2);
            auto publish=[&](steady_clock::time_point at){
                rawColors=colors;contrast.apply(colors,c,float(duration<double,std::milli>(at-lastColorTime).count()));lastColorTime=at;
                std::lock_guard lock(mutex_);target_=colors;state_.capturedColors=rawColors;state_.capturedTarget=colors;hasTarget_=true;state_.frames++;
            };
            while(!stop.stop_requested()) {
                if(!outputReady_) {
                    {std::lock_guard lock(mutex_);state_.capture=L"Capture en pause : contrôleur déconnecté";}
                    std::this_thread::sleep_for(milliseconds(100));
                    next=steady_clock::now();
                    continue;
                }
                const auto begin=steady_clock::now();
                if(lightingMode(mode)) {
                    nl::Effect effect;{std::lock_guard lock(mutex_);effect=effect_;}
                    const auto lit=nl::renderEffect(effect,c.count(),duration<double>(begin-started).count());
                    // Effects are drawn along the cable; the pipeline works in zone order.
                    for(size_t i=0;i<lit.size();++i)colors[nl::zoneIndex(i,c)]={nl::srgbToLinear(lit[i].r),nl::srgbToLinear(lit[i].g),nl::srgbToLinear(lit[i].b)};
                    std::lock_guard lock(mutex_);target_=colors;state_.capturedColors=colors;state_.capturedTarget=colors;hasTarget_=true;state_.frames++;
                    state_.capture=mode==fixedColorMode?L"Éclairage : couleur fixe":L"Éclairage : "+effect.name;
                } else if(mode) {
                    std::fill(colors.begin(),colors.end(),nl::Color{});
                    if(mode<5) for(auto& v:colors) v=mode==1?nl::Color{.25f,0,0}:mode==2?nl::Color{0,.25f,0}:mode==3?nl::Color{0,0,.25f}:nl::Color{.25f,.25f,.25f};
                    else if(mode==5) colors[size_t(duration_cast<milliseconds>(begin.time_since_epoch()).count()/400)%colors.size()]={.25f,.25f,.25f};
                    else {
                        colors[0]=mode==6?nl::Color{.25f,.25f,.25f}:nl::Color{.25f,0,0};
                        if(mode==7&&colors.size()>1)colors[1]={0,.25f,0};
                    }
                    std::lock_guard lock(mutex_);target_=colors;state_.capturedColors=colors;state_.capturedTarget=colors;hasTarget_=true;state_.frames++;
                    state_.capture=L"Mire LED (capture de l'écran suspendue)";
                } else try {
                    if(!capture&&begin>=retry) capture=std::make_unique<nl::Capture>(c);
                    if(capture) {
                        bool submitted=false;
                        if(capture->tick(colors,&submitted))publish(begin);
                        {
                            std::lock_guard lock(mutex_);
                            state_.desktopFrames+=capture->takePresented();
                            // Short lines for the narrow status card (contrast and averaging
                            // are already shown in the profile card).
                            state_.capture=L"Capture : DXGI + calcul GPU";
                            if(c.blackBars){
                                const auto b=capture->bars();state_.content=nl::contentArea(b);
                                auto percent=[](float v){return std::to_wstring(int(std::lround(v*100)))+L" %";};
                                state_.capture+=b.top==0&&b.left==0?std::wstring(L"\nBandes noires : aucune"):L"\nBandes : "+(b.top>0?L"haut/bas "+percent(b.top):std::wstring())+(b.top>0&&b.left>0?L" · ":L"")+(b.left>0?L"côtés "+percent(b.left):std::wstring());
                            }
                            state_.captureMs=duration<double,std::milli>(steady_clock::now()-begin).count();
                        }
                        if(submitted&&!stop.stop_requested()){
                            pacer.sleepUntil(steady_clock::now()+readback);
                            if(capture->collect(colors))publish(steady_clock::now());
                        }
                    }
                } catch(const std::exception& e) {
                    capture.reset();retry=begin+seconds(5);
                    std::lock_guard lock(mutex_);state_.capture=wide(e.what());state_.reconnects++;
                }
                next+=period;
                if(next<steady_clock::now()) next=steady_clock::now();
                pacer.sleepUntil(next);
            }
        });
        outputThread_=std::jthread([this,c,mode,initial=std::move(initialOutput)](std::stop_token stop) mutable {
            SetThreadDescription(GetCurrentThread(),L"Nullight output");SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
            nl::Pacer pacer;
            std::unique_ptr<nl::Output> output=std::move(initial);
            std::vector<nl::Color> target(c.count()),smoothed(c.count());
            auto previous=steady_clock::now(),next=previous,retry=previous+(output?seconds(0):seconds(5)),ready=previous;
            if(c.protocol==2)ready+=milliseconds(1500);
            bool initialized=false;
            const double fps=c.protocol==2?std::min(double(c.fps),nl::serialMaxFps(c.count(),c.baud)*.8):c.fps;
            auto encodingConfig=c;
            // Physical wiring diagnostics must not be moved by screen-zone mapping.
            if(mode==6||mode==7){encodingConfig.offset=0;encodingConfig.reverse=false;}
            neutralizeForMode(encodingConfig,mode); // Calibration patterns remain unmodified.
            while(!stop.stop_requested()) {
                auto now=steady_clock::now();bool valid;
                // Reconnect without doing color conversion or capture work while disconnected.
                if(!output) {
                    if(now>=retry) try {
                        output=std::make_unique<nl::Output>(c);outputReady_=true;
                        ready=now+(c.protocol==2?milliseconds(1500):milliseconds(0));
                    } catch(const std::exception& e) {
                        retry=now+seconds(5);
                        std::lock_guard lock(mutex_);state_.output=wide(e.what())+L" | nouvel essai dans 5 s";state_.reconnects++;
                    }
                    if(!output){std::this_thread::sleep_for(milliseconds(100));next=steady_clock::now();previous=next;continue;}
                }
                { std::lock_guard lock(mutex_);target=target_;valid=hasTarget_; }
                if(valid) {
                    if(!initialized){smoothed=target;initialized=true;}
                    nl::smooth(smoothed,target,nl::smoothingAlpha(float(duration<double,std::milli>(now-previous).count()),c.smoothMs));
                    try {
                        if(output&&now>=ready) {
                            const auto bytes=nl::encode(smoothed,encodingConfig);output->send(bytes);
                            std::lock_guard lock(mutex_);state_.sends++;
                            state_.output=c.protocol==0?L"Simulation : aucun contrôleur commandé":c.protocol==1?L"DDP : paquets réseau envoyés":L"Adalight : trames USB envoyées";
                        } else if(output) {std::lock_guard lock(mutex_);state_.output=L"Initialisation USB : attente du contrôleur…";}
                    } catch(const std::exception& e) {
                        output.reset();outputReady_=false;retry=now+seconds(5);
                        std::lock_guard lock(mutex_);state_.output=wide(e.what());state_.reconnects++;
                    }
                    { std::lock_guard lock(mutex_);state_.colors=smoothed; }
                }
                previous=now;
                next+=duration_cast<steady_clock::duration>(duration<double>(1.0/fps));
                if(next<steady_clock::now()) next=steady_clock::now();
                pacer.sleepUntil(next);
            }
            if(blackoutRequested_) {
                try {
                    if(!output&&c.protocol!=0)throw std::runtime_error("Extinction impossible : controleur deconnecte.");
                    if(output)output->blackout(c.count());
                    std::lock_guard lock(mutex_);
                    state_.colors.assign(c.count(),{});
                    state_.capturedTarget.assign(c.count(),{});
                    state_.capture=L"Capture arretee";
                    state_.output=c.protocol==0?L"Simulation arrêtée":L"Trame noire envoyée. Extinction physique à vérifier.";
                }catch(const std::exception& e){std::lock_guard lock(mutex_);state_.output=wide(e.what());}
            }
        });
    }
};
Engine engine;
HFONT font=nullptr,titleFont=nullptr;
int page=0,buildingPage=-1;
std::vector<HWND> pageControls[6];
HWND navigation[6]{},pageTitle=nullptr,pageSubtitle=nullptr,helpText=nullptr,helpTitle=nullptr;
HWND statLeds=nullptr,statCapture=nullptr,statState=nullptr,setupSummary=nullptr;
HWND previewDetail=nullptr;
HWND previewTransitions=nullptr,previewAfterLabel=nullptr,previewBeforeLabel=nullptr,previewShape=nullptr;
HDC backdropDC=nullptr;
HBITMAP backdrop=nullptr;int backdropPage=-1,backdropWidth=0,backdropHeight=0;
HWND mainWindow=nullptr,statusWindow=nullptr,monitorControl=nullptr,protocolControl=nullptr,orderControl=nullptr,modeControl=nullptr;
nl::Config activeConfig;
nl::Config extraSettings;
bool hasConfig=false;
HWND patternWindow=nullptr;
// In-game tracking page, overlay and notification area.
HWND blackBarsToggle=nullptr; // Capture page: letterbox / pillarbox detection.
HWND overlayToggle=nullptr,overlayMonitorControl=nullptr,overlayCornerControl=nullptr,elevateButton=nullptr,trayToggle=nullptr,telemetryText=nullptr,overlayState=nullptr,ringToggle=nullptr;
nl::Overlay overlay;
nl::ScreenMarkers screenMarkers; // LED zone outline and LED color ring on the captured screen.
bool interfaceReady=false;
std::vector<nl::Screen> screenList;
struct Field { const wchar_t* key; const wchar_t* label; const wchar_t* initial; HWND control=nullptr; };
std::vector<Field> fields{
    {L"top",L"LED en haut",L"60"},{L"right",L"LED a droite",L"34"},
    {L"bottom",L"LED en bas",L"60"},{L"left",L"LED a gauche",L"34"},
    {L"offset",L"Decalage premiere LED",L"0"},{L"reverse",L"Sens inverse (0 / 1)",L"0"},
    {L"depth",L"Profondeur des bords (%)",L"8"},{L"fps",L"Cadence LED (1 a 144)",L"60"},
    {L"samples",L"Precision (64 / 256 / 1024)",L"256"},{L"smooth",L"Lissage (millisecondes)",L"45"},
    {L"brightness",L"Luminosite (%)",L"65"},{L"gamma",L"Gamma de sortie",L"1"},
    {L"red",L"Gain rouge (0 a 3)",L"1"},{L"green",L"Gain vert (0 a 3)",L"1"},
    {L"blue",L"Gain bleu (0 a 3)",L"1"},{L"black",L"Seuil noir lineaire (%)",L"0.3"},
    {L"cropX",L"Marge gauche/droite (%)",L"0"},{L"cropY",L"Marge haut/bas (%)",L"0"},
    {L"host",L"Adresse IPv4 WLED / DDP",L"192.168.1.50"},{L"serial",L"Port USB (ex. COM3)",L"COM3"},
    {L"baud",L"Debit USB du firmware",L"115200"},{L"hdrWhite",L"Blanc HDR (nits, experimental)",L"203"}
};
std::wstring textOf(HWND h) {int n=GetWindowTextLengthW(h);std::wstring s(n+1,0);GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
int activeMode=0;
std::wstring decimal(double value,int digits){std::wostringstream s;s<<std::fixed<<std::setprecision(digits)<<value;auto text=s.str();std::replace(text.begin(),text.end(),L'.',L',');return text;}
// Lines shared by the overlay and the "Suivi en jeu" page. Rates are measured
// between samples at least 400 ms apart, whichever of the two asks first.
class Telemetry {
    steady_clock::time_point last_{};
    uint64_t frames_=0,sends_=0,desktop_=0;
    bool primed_=false;
    double captureRate_=0,sendRate_=0,desktopRate_=0;
    std::vector<std::wstring> lines_;
public:
    nl::FrameMonitor monitor;
    std::vector<std::wstring> lines(){
        const auto now=steady_clock::now();
        if(!lines_.empty()&&now-last_<milliseconds(400))return lines_;
        const auto s=engine.snapshot();
        if(primed_){
            const double dt=std::max(.001,duration<double>(now-last_).count());
            captureRate_=(s.frames>=frames_?s.frames-frames_:0)/dt;
            sendRate_=(s.sends>=sends_?s.sends-sends_:0)/dt;
            desktopRate_=(s.desktopFrames>=desktop_?s.desktopFrames-desktop_:0)/dt;
        }
        frames_=s.frames;sends_=s.sends;desktop_=s.desktopFrames;last_=now;primed_=true;
        std::vector<std::wstring> l;
        switch(monitor.state()){
        case nl::FrameMonitor::State::Running:{
            const auto r=monitor.reading();
            if(r.pid&&r.stats.fps>0){
                l.push_back(r.kernel?r.process+L"  ·  mesure pilote":r.process); // Kernel events: Vulkan, OpenGL...
                l.push_back(L"FPS  "+decimal(r.stats.fps,0)+L"    1 % bas  "+(r.stats.lowFps>0?decimal(r.stats.lowFps,0):std::wstring(L"–")));
                l.push_back(L"Temps d'image  "+decimal(r.stats.frameMs,1)+L" ms");
            }else{l.push_back(L"Nullight");l.push_back(L"Aucun jeu détecté");}
            break;}
        case nl::FrameMonitor::State::NeedsAdmin:l.push_back(L"Nullight");l.push_back(L"FPS du jeu : mode administrateur requis");break;
        case nl::FrameMonitor::State::Failed:l.push_back(L"Nullight");l.push_back(L"FPS du jeu indisponibles");break;
        default:l.push_back(L"Nullight");break;
        }
        if(engine.running()&&activeMode==0){
            l.push_back(L"Écran  "+decimal(desktopRate_,0)+L" images/s");
            l.push_back(L"Capture  "+decimal(captureRate_,0)+L"/s    LED  "+decimal(sendRate_,0)+L"/s");
        }else if(engine.running())l.push_back(L"LED  "+decimal(sendRate_,0)+L"/s (mire)");
        else l.push_back(L"Ambilight à l'arrêt");
        lines_=std::move(l);return lines_;
    }
};
Telemetry telemetry;
bool sidebarOpen=false;
std::vector<std::pair<HWND,RECT>> contentControls;
int contentX(int x){return sidebarOpen?x:96+MulDiv(x-232,1056,920);}
RECT contentRect(RECT r){r.left=contentX(r.left);r.right=contentX(r.right);return r;}
HWND control(const wchar_t* kind,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0) {
    if(_wcsicmp(kind,WC_COMBOBOXW)==0)h=nl::ui::choiceHeight;
    RECT logical{x,y,x+w,y+h};bool content=x>=232;if(content){auto mapped=contentRect(logical);x=mapped.left;w=mapped.right-mapped.left;}
    auto hwnd=_wcsicmp(kind,WC_COMBOBOXW)==0?nl::ui::createCombo(mainWindow,text,style,x,y,w,h,id):CreateWindowExW(0,kind,text,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|style,x,y,w,h,mainWindow,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
    if(content)contentControls.push_back({hwnd,logical});
    SendMessageW(hwnd,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);nl::ui::style(hwnd);
    if(buildingPage>=0)pageControls[buildingPage].push_back(hwnd);
    return hwnd;
}
std::filesystem::path iniPath(){return directory()/L"Nullight.ini";}
std::wstring setting(const wchar_t* key,const wchar_t* fallback) {
    wchar_t value[256];GetPrivateProfileStringW(L"Nullight",key,fallback,value,256,iniPath().c_str());return value;
}
int selection(HWND h){return int(SendMessageW(h,CB_GETCURSEL,0,0));}
LRESULT CALLBACK patternProc(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if(message==WM_KEYDOWN&&wp==VK_ESCAPE){DestroyWindow(window);return 0;}
    if(message==WM_LBUTTONDOWN){DestroyWindow(window);return 0;}
    if(message==WM_DESTROY){patternWindow=nullptr;return 0;}
    if(message==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);RECT full{};GetClientRect(window,&full);
        int w=full.right,h=full.bottom;
        RECT blocks[]{{0,0,w/2,h/2},{w/2,0,w,h/2},{0,h/2,w/2,h},{w/2,h/2,w,h}};
        COLORREF colors[]{RGB(255,0,0),RGB(0,255,0),RGB(0,0,255),RGB(255,255,0)};
        for(int i=0;i<4;++i){auto brush=CreateSolidBrush(colors[i]);FillRect(dc,&blocks[i],brush);DeleteObject(brush);}
        RECT label{w/2-230,h/2-25,w/2+230,h/2+25};FillRect(dc,&label,GetSysColorBrush(COLOR_WINDOW));
        SetBkMode(dc,TRANSPARENT);DrawTextW(dc,L"Mire capture : Echap ou clic pour fermer",-1,&label,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        EndPaint(window,&ps);return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}
void showPattern() {
    if(!engine.running()||!hasConfig||selection(modeControl)!=0)throw std::runtime_error("Demarrez d'abord le mode Capture ecran, puis ouvrez la mire ecran.");
    const auto list=nl::screens();if(size_t(activeConfig.monitor)>=list.size())throw std::runtime_error("Ecran indisponible.");
    const auto r=list[activeConfig.monitor].desc.DesktopCoordinates;
    if(patternWindow){SetForegroundWindow(patternWindow);return;}
    patternWindow=CreateWindowExW(WS_EX_TOPMOST,L"NullightPattern",L"Mire ecran Nullight",WS_POPUP|WS_VISIBLE,r.left,r.top,r.right-r.left,r.bottom-r.top,mainWindow,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!patternWindow)throw std::runtime_error("Impossible d'ouvrir la mire ecran.");
    SetForegroundWindow(patternWindow);SetFocus(patternWindow);
}
RECT capturedMonitor();
// "Forme d'écran" preview: two small screens with the captured monitor's aspect ratio.
// Left: every zone at its place, filled with the captured color. Right: the LEDs at
// their physical positions around the screen, in the color estimated on the wall.
bool screenShapedPreview(){return previewShape&&selection(previewShape)==1;}
// Logical area repainted for the preview: the strip, or the whole card in screen view.
RECT previewArea(){return screenShapedPreview()?RECT{252,292,812,612}:RECT{405,295,812,470};}
int previewSelected=-1; // Physical LED last clicked in the screen view.
// Screen view: one screen with the captured monitor's aspect ratio. Inside, every
// zone at its place in the captured color; around it, one dot per LED at its
// physical position in the color estimated on the wall, like the real setup.
struct ScreenPreview{RECT screen;int ring,gap;};
ScreenPreview screenPreviewLayout(){
    const RECT area=previewArea();const int left=contentX(area.left),right=contentX(area.right),ring=14,gap=4;
    const RECT monitor=capturedMonitor();const double aspect=double(std::max<LONG>(1,monitor.right-monitor.left))/double(std::max<LONG>(1,monitor.bottom-monitor.top));
    const int boxWidth=right-left-2*(ring+gap),boxHeight=area.bottom-area.top-2*(ring+gap);
    int w=boxWidth,h=int(w/aspect);if(h>boxHeight){h=boxHeight;w=int(h*aspect);}
    const int cx=(left+right)/2,top=int(area.top)+ring+gap+(boxHeight-h)/2;
    return {RECT{cx-w/2,top,cx-w/2+w,top+h},ring,gap};
}
// Centre of the dot of physical LED `i` around the screen.
POINT previewDot(const ScreenPreview& layout,nl::LedPoint p){
    const RECT& r=layout.screen;const int w=r.right-r.left,h=r.bottom-r.top,out=layout.gap+layout.ring/2;
    const float distances[]{p.y,1-p.x,1-p.y,p.x};const int edge=int(std::min_element(distances,distances+4)-distances);
    const int x=r.left+int(std::lround(std::clamp(p.x,0.f,1.f)*w)),y=r.top+int(std::lround(std::clamp(p.y,0.f,1.f)*h));
    return edge==0?POINT{x,r.top-out}:edge==1?POINT{r.right+out-1,y}:edge==2?POINT{x,r.bottom+out-1}:POINT{r.left-out,y};
}
// Physical LED under a click: the nearest dot, else the zone under the pointer, or -1.
int screenPreviewHit(int x,int y){
    if(!hasConfig)return -1;const auto layout=screenPreviewLayout();
    const auto points=nl::physicalPositions(activeConfig);int best=-1;long bestDistance=16*16;
    for(size_t i=0;i<points.size();++i){const auto d=previewDot(layout,points[i]);const long dx=d.x-x,dy=d.y-y;if(dx*dx+dy*dy<bestDistance){bestDistance=dx*dx+dy*dy;best=int(i);}}
    if(best>=0)return best;
    const RECT& b=layout.screen;
    if(x>=b.left&&x<b.right&&y>=b.top&&y<b.bottom){
        const float u=float(x-b.left)/float(b.right-b.left),v=float(y-b.top)/float(b.bottom-b.top);
        const auto zones=nl::mapToContent(nl::makeZones(activeConfig),engine.snapshot().content);
        for(size_t z=0;z<zones.size();++z)if(u>=zones[z].left&&u<=zones[z].right&&v>=zones[z].top&&v<=zones[z].bottom)return int(nl::physicalIndex(z,activeConfig));
    }
    return -1;
}
void paintScreenPreview(HDC dc,const nl::ColorComparison* comparison,const nl::Config& previewConfig){
    const auto layout=screenPreviewLayout();const RECT& b=layout.screen;
    auto captionFont=CreateFontW(-14,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    auto oldFont=SelectObject(dc,captionFont);SetTextColor(dc,nl::ui::muted);SetBkMode(dc,TRANSPARENT);
    auto screenBrush=CreateSolidBrush(RGB(6,8,14));FillRect(dc,&b,screenBrush);DeleteObject(screenBrush);
    auto frame=[&](const RECT& r,COLORREF color,int inset,int width){auto pen=CreatePen(PS_SOLID,width,color);auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));Rectangle(dc,r.left-inset,r.top-inset,r.right+inset,r.bottom+inset);SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);};
    auto caption=[&](const std::wstring& text){RECT r{b.left+30,b.top+30,b.right-30,b.bottom-30};DrawTextW(dc,text.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_WORDBREAK|DT_NOPREFIX);};
    const int count=activeConfig.count();if(previewSelected>=count)previewSelected=-1;
    if(!comparison){caption(L"Capture à l'arrêt");frame(b,RGB(70,80,110),1,1);SelectObject(dc,oldFont);DeleteObject(captionFont);return;}
    // Inside: zones at their place (mapped inside black bars), captured colors.
    const auto zones=nl::mapToContent(nl::makeZones(activeConfig),engine.snapshot().content);
    const int bw=b.right-b.left,bh=b.bottom-b.top;
    auto zoneRect=[&](size_t z){return RECT{b.left+int(zones[z].left*bw),b.top+int(zones[z].top*bh),b.left+std::max(int(zones[z].left*bw)+1,int(std::ceil(zones[z].right*bw))),b.top+std::max(int(zones[z].top*bh)+1,int(std::ceil(zones[z].bottom*bh)))};};
    for(size_t z=0;z<zones.size();++z){
        const RECT r=zoneRect(z);
        auto brush=CreateSolidBrush(RGB(comparison->source[z*3],comparison->source[z*3+1],comparison->source[z*3+2]));FillRect(dc,&r,brush);DeleteObject(brush);
    }
    std::wstring text=L"Dedans : couleurs de ton écran\nAutour : LED après réglages\nClique une LED ou une zone";
    if(previewSelected>=0){
        const auto walk=nl::screenWalk(activeConfig);const wchar_t* sides[]{L"haut",L"droite",L"bas",L"gauche"};int edge=0;
        for(int e=0;e<4;++e)if(std::find(walk[e].begin(),walk[e].end(),size_t(previewSelected))!=walk[e].end())edge=e;
        text=L"LED "+std::to_wstring(previewSelected+1)+L" · "+sides[edge]+L"\nsa zone est encadrée en blanc";
    }
    caption(text);
    if(previewSelected>=0)frame(zoneRect(nl::zoneIndex(size_t(previewSelected),activeConfig)),RGB(255,255,255),0,2);
    // Around: one dot per physical LED, sized to the densest edge.
    const auto points=nl::physicalPositions(activeConfig);int perEdge[4]{};
    for(const auto& p:points){const float d[]{p.y,1-p.x,1-p.y,p.x};++perEdge[std::min_element(d,d+4)-d];}
    float spacing=float(layout.ring);
    for(int e=0;e<4;++e)if(perEdge[e])spacing=std::min(spacing,float(e%2==0?bw:bh)/float(perEdge[e]));
    const int size=std::clamp(int(spacing)-1,3,layout.ring);
    for(size_t i=0;i<points.size();++i){
        const size_t zone=nl::zoneIndex(i,activeConfig);
        const auto c=nl::estimateLedSrgb({comparison->corrected[zone*3]/255.f,comparison->corrected[zone*3+1]/255.f,comparison->corrected[zone*3+2]/255.f},previewConfig);
        const auto d=previewDot(layout,points[i]);RECT r{d.x-size/2,d.y-size/2,d.x-size/2+size,d.y-size/2+size};
        auto brush=CreateSolidBrush(RGB(int(c.r*255+.5f),int(c.g*255+.5f),int(c.b*255+.5f)));FillRect(dc,&r,brush);DeleteObject(brush);
        if(int(i)==previewSelected)frame(r,RGB(255,255,255),2,2);
    }
    frame(b,RGB(70,80,110),1,1);
    SelectObject(dc,oldFont);DeleteObject(captionFont);
}
void paintColorStrip(HDC dc) {
    if(!hasConfig)return;
    if(screenShapedPreview()){
        if(!engine.running()){paintScreenPreview(dc,nullptr,activeConfig);return;}
        const auto state=engine.snapshot();
        if(state.colors.size()!=size_t(activeConfig.count())||state.capturedTarget.size()!=state.capturedColors.size()||state.capturedColors.empty())return;
        const bool transitions=SendMessageW(previewTransitions,BM_GETCHECK,0,0)==BST_CHECKED;
        auto previewConfig=activeConfig;neutralizeForMode(previewConfig,activeMode);
        const auto comparison=nl::compareColors(state.capturedColors,transitions?state.colors:state.capturedTarget,previewConfig);
        paintScreenPreview(dc,&comparison,previewConfig);return;
    }
    const int left=contentX(405),right=contentX(812),width=right-left;
    const auto walk=nl::screenWalk(activeConfig);const int counts[]{int(walk[0].size()),int(walk[1].size()),int(walk[2].size()),int(walk[3].size())};std::vector<size_t> ordered;for(const auto& group:walk)ordered.insert(ordered.end(),group.begin(),group.end());
    const wchar_t* names[]{L"Haut →",L"Droite ↓",L"Bas ←",L"Gauche ↑"};
    int start=0;auto captionFont=CreateFontW(-12,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto oldFont=SelectObject(dc,captionFont);SetTextColor(dc,nl::ui::muted);SetBkMode(dc,TRANSPARENT);
    for(int side=0;side<4;++side){RECT label{left+width*start/activeConfig.count(),295,left+width*(start+counts[side])/activeConfig.count(),316};if(counts[side])DrawTextW(dc,names[side],-1,&label,DT_CENTER|DT_SINGLELINE|DT_END_ELLIPSIS);start+=counts[side];}
    SelectObject(dc,oldFont);DeleteObject(captionFont);
    if(!engine.running()){
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,nl::ui::muted);auto previous=SelectObject(dc,font);
        RECT top{left,343,right,367},bottom{left,423,right,447};DrawTextW(dc,L"Capture à l'arrêt",-1,&top,DT_CENTER|DT_SINGLELINE);DrawTextW(dc,L"Démarre pour comparer les couleurs",-1,&bottom,DT_CENTER|DT_SINGLELINE);SelectObject(dc,previous);return;
    }
    auto state=engine.snapshot();if(state.colors.empty()||state.colors.size()!=size_t(activeConfig.count()))return;
    const bool transitions=SendMessageW(previewTransitions,BM_GETCHECK,0,0)==BST_CHECKED;
    if(state.capturedTarget.size()!=state.capturedColors.size())return;
    auto previewConfig=activeConfig;neutralizeForMode(previewConfig,activeMode);
    auto comparison=nl::compareColors(state.capturedColors,transitions?state.colors:state.capturedTarget,previewConfig);
    auto draw=[&](std::span<const uint8_t> rgb,int y,bool estimated){
        const size_t count=rgb.size()/3;std::vector<uint32_t> pixels(count);
        for(size_t i=0;i<count;++i){
            size_t zone=nl::zoneIndex(ordered[i],activeConfig);
            nl::Color color{rgb[zone*3]/255.f,rgb[zone*3+1]/255.f,rgb[zone*3+2]/255.f};
            if(estimated)color=nl::estimateLedSrgb(color,previewConfig);
            pixels[i]=(uint32_t(std::lround(color.r*255))<<16)|(uint32_t(std::lround(color.g*255))<<8)|uint32_t(std::lround(color.b*255));
        }
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=LONG(count);info.bmiHeader.biHeight=-1;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,left,y,width,50,0,0,int(count),1,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        int offset=0;auto divider=CreateSolidBrush(nl::ui::background);
        for(int side=0;side<3;++side){offset+=counts[side];RECT line{left+width*offset/int(count),y,left+2+width*offset/int(count),y+50};FillRect(dc,&line,divider);}DeleteObject(divider);
    };
    draw(comparison.corrected,410,true);draw(comparison.source,330,false);
}
void saveSettings() {
    const auto path=iniPath();
    if(std::filesystem::exists(path))std::filesystem::copy_file(path,path.wstring()+L".bak",std::filesystem::copy_options::overwrite_existing);
    if(!extraSettings.customZones.empty()){
        const auto zones=directory()/L"Nullight.zones";
        if(std::filesystem::exists(zones))std::filesystem::copy_file(zones,zones.wstring()+L".bak",std::filesystem::copy_options::overwrite_existing);
        nl::writeZones(zones.wstring(),extraSettings.customZones);
    }
    if(!extraSettings.ledPositions.empty()){
        auto positions=directory()/L"Nullight.positions";if(std::filesystem::exists(positions))std::filesystem::copy_file(positions,positions.wstring()+L".bak",std::filesystem::copy_options::overwrite_existing);
        nl::writePositions(positions.wstring(),extraSettings.ledPositions);
    }
    WritePrivateProfileStringW(L"Nullight",L"freePositions",extraSettings.ledPositions.empty()?L"0":L"1",path.c_str());
    for(const auto& f:fields) if(!WritePrivateProfileStringW(L"Nullight",f.key,textOf(f.control).c_str(),path.c_str())) throw std::runtime_error("Impossible d'enregistrer Nullight.ini a cote du logiciel.");
    for(auto [key,hwnd]:std::vector<std::pair<const wchar_t*,HWND>>{{L"monitor",monitorControl},{L"protocol",protocolControl},{L"order",orderControl}})
        WritePrivateProfileStringW(L"Nullight",key,std::to_wstring(selection(hwnd)).c_str(),path.c_str());
    for(auto [key,value]:std::vector<std::pair<const wchar_t*,float>>{{L"whiteCompensation",extraSettings.whiteCompensation},{L"ledCorrection",extraSettings.ledCorrection},{L"vibrance",extraSettings.vibrance},{L"dominance",extraSettings.dominance},{L"contrastStrength",extraSettings.contrastStrength},{L"verticalDepth",extraSettings.verticalDepth},{L"saturation",extraSettings.saturation},{L"gammaR",extraSettings.channelGamma.r},{L"gammaG",extraSettings.channelGamma.g},{L"gammaB",extraSettings.channelGamma.b},{L"customZones",extraSettings.customZones.empty()?0.f:1.f}})
        if(!WritePrivateProfileStringW(L"Nullight",key,std::to_wstring(value).c_str(),path.c_str()))throw std::runtime_error("Echec de sauvegarde des parametres avances.");
    WritePrivateProfileStringW(L"Nullight",L"captureFps",std::to_wstring(extraSettings.captureFps).c_str(),path.c_str());
    WritePrivateProfileStringW(L"Nullight",L"averaging",std::to_wstring(extraSettings.averaging).c_str(),path.c_str());
    WritePrivateProfileStringW(L"Nullight",L"ledProfile",std::to_wstring(extraSettings.ledProfile).c_str(),path.c_str());
    WritePrivateProfileStringW(L"Nullight",L"blackBars",blackBarsToggle&&SendMessageW(blackBarsToggle,BM_GETCHECK,0,0)==BST_CHECKED?L"1":L"0",path.c_str());
}
nl::Config readConfig() {
    nl::Config c=extraSettings;
    c.blackBars=blackBarsToggle&&SendMessageW(blackBarsToggle,BM_GETCHECK,0,0)==BST_CHECKED;
    auto get=[](size_t i){return textOf(fields.at(i).control);};
    auto number=[&](size_t i){auto s=get(i);std::replace(s.begin(),s.end(),L',',L'.');size_t end=0;float v=std::stof(s,&end);if(end!=s.size()||!std::isfinite(v))throw std::runtime_error("Nombre invalide dans les reglages.");return v;};
    auto integer=[&](size_t i){float v=number(i);if(v!=std::floor(v)||v<0||v>4000000)throw std::runtime_error("Ce reglage attend un nombre entier positif ou nul.");return int(v);};
    c.monitor=selection(monitorControl);c.protocol=selection(protocolControl);
    c.top=integer(0);c.right=integer(1);c.bottom=integer(2);c.left=integer(3);c.offset=integer(4);
    const auto reverse=integer(5);if(reverse>1)throw std::runtime_error("Sens inverse : 0 ou 1.");c.reverse=reverse==1;
    c.depth=number(6)/100;c.fps=integer(7);c.samples=integer(8);c.smoothMs=number(9);
    c.brightness=number(10)/100;c.gamma=number(11);c.gain={number(12),number(13),number(14)};c.black=number(15)/100;
    c.cropX=number(16)/100;c.cropY=number(17)/100;c.host=get(18);c.serial=get(19);c.baud=integer(20);c.hdrWhite=number(21);
    const char* orders[]{"RGB","GRB","BGR","RBG","GBR","BRG"};
    const int order=selection(orderControl);if(order<0||order>5)throw std::runtime_error("Choisissez l'ordre RGB.");c.order=orders[order];
    c.validate();return c;
}
void updateEditedConfig(const nl::Config& c){
    const float values[]{float(c.top),float(c.right),float(c.bottom),float(c.left),float(c.offset),c.reverse?1.f:0.f,c.depth*100};
    for(int i=0;i<7;++i)nl::ui::setText(fields[i].control,std::to_wstring(values[i]).c_str());
    nl::ui::setText(fields[7].control,std::to_wstring(c.fps).c_str());
    nl::ui::setText(fields[8].control,std::to_wstring(c.samples).c_str());
    nl::ui::setText(fields[9].control,std::to_wstring(c.smoothMs).c_str());
    extraSettings=c;activeConfig=c;hasConfig=true;saveSettings();
    for(int i:{0,1,2,3,4,5,6,16,17})EnableWindow(fields[i].control,c.customZones.empty());
    nl::ui::setText(statusWindow,L"Reglages enregistres. Cliquez sur Appliquer et demarrer pour les tester.");
    InvalidateRect(mainWindow,nullptr,FALSE);
}
void refreshScreens() {
    screenList=nl::screens();SendMessageW(monitorControl,CB_RESETCONTENT,0,0);
    if(overlayMonitorControl)SendMessageW(overlayMonitorControl,CB_RESETCONTENT,0,0);
    for(const auto& s:screenList) {
        auto r=s.desc.DesktopCoordinates;
        std::wstring name=std::wstring(s.desc.DeviceName)+L" | "+std::to_wstring(r.right-r.left)+L" x "+std::to_wstring(r.bottom-r.top);
        SendMessageW(monitorControl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
        if(overlayMonitorControl)SendMessageW(overlayMonitorControl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name.c_str()));
    }
    int index=0;try{index=std::stoi(setting(L"monitor",L"0"));}catch(...){}
    SendMessageW(monitorControl,CB_SETCURSEL,index>=0&&size_t(index)<screenList.size()?index:0,0);
    if(overlayMonitorControl){
        int overlayIndex=0;try{overlayIndex=std::stoi(setting(L"overlayMonitor",L"0"));}catch(...){}
        SendMessageW(overlayMonitorControl,CB_SETCURSEL,overlayIndex>=0&&size_t(overlayIndex)<screenList.size()?overlayIndex:0,0);
    }
}
void exportReport() {
    const auto s=engine.snapshot();const auto file=directory()/L"diagnostic-Nullight.txt";
    std::ofstream out(file);
    if(!out)throw std::runtime_error("Impossible de creer le rapport a cote du logiciel.");
    out<<"Nullight " NULLIGHT_VERSION " - diagnostic\nCapture: "<<s.frames<<" images nouvelles\nSortie: "<<s.sends<<" trames soumises\nErreurs/reconnexions: "<<s.reconnects<<"\nDernier appel capture CPU (ms): "<<s.captureMs<<"\n";
    if(hasConfig)out<<"LED: "<<activeConfig.count()<<"\nCadence demandee: "<<activeConfig.fps<<"\nEchantillons par LED: "<<activeConfig.samples<<"\nProtocole: "<<activeConfig.protocol<<"\nDebit USB: "<<activeConfig.baud<<"\nLimite theorique USB: "<<nl::serialMaxFps(activeConfig.count(),activeConfig.baud)<<" fps\n";
    if(hasConfig)out<<"LED haut/droite/bas/gauche: "<<activeConfig.top<<"/"<<activeConfig.right<<"/"<<activeConfig.bottom<<"/"<<activeConfig.left
        <<"\nCapture demandee: "<<activeConfig.captureFps<<"\nDecalage: "<<activeConfig.offset<<"\nSens inverse: "<<activeConfig.reverse<<"\nZones personnalisees: "<<activeConfig.customZones.size()
        <<"\nOrdre RGB: "<<activeConfig.order<<"\nSaturation: "<<activeConfig.saturation<<"\nGamma RGB: "<<activeConfig.channelGamma.r<<"/"<<activeConfig.channelGamma.g<<"/"<<activeConfig.channelGamma.b<<"\n";
    if(hasConfig)out<<"Compensation du blanc (%): "<<activeConfig.whiteCompensation*100<<"\n";
    if(hasConfig)out<<"Detection des bandes noires: "<<(activeConfig.blackBars?"oui":"non")<<"\n";
    if(hasConfig)out<<"Profil LED: "<<activeConfig.ledProfile<<"\nCorrection des LED (%): "<<activeConfig.ledCorrection*100<<"\nVibrance (%): "<<activeConfig.vibrance*100<<"\nCouleur dominante (%): "<<activeConfig.dominance*100<<"\n";
    if(hasConfig)out<<"Contraste naturel (%): "<<activeConfig.contrastStrength*100<<"\n";
    if(hasConfig)out<<"Calcul des couleurs: "<<(activeConfig.averaging==1?"moyenne visuelle":"moyenne lumineuse")<<"\nGamma global: "<<activeConfig.gamma<<"\n";
    auto writeWide=[&](const std::wstring& w){int n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);std::string v(n,0);WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),v.data(),n,nullptr,nullptr);out<<v<<'\n';};
    writeWide(s.capture);writeWide(s.output);
    out<<"Ne mesure pas les FPS du jeu ni la reception physique des LED.\n";out.close();
    MessageBoxW(mainWindow,(L"Rapport enregistre :\n"+file.wstring()).c_str(),L"Diagnostic",MB_OK);
}
constexpr UINT trayMessage=WM_APP+1;
UINT taskbarCreatedMessage=0,showWindowMessage=0;
bool trayAdded=false,trayHintShown=false;
bool checked(HWND h){return h&&SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
// The ETW frame monitor runs only while someone looks at its numbers.
void syncMonitor(){
    const bool needed=overlay.visible()||(page==4&&mainWindow&&IsWindowVisible(mainWindow)&&!IsIconic(mainWindow));
    const auto state=telemetry.monitor.state();
    if(!needed&&state!=nl::FrameMonitor::State::Stopped)telemetry.monitor.stop();
    else if(needed&&state==nl::FrameMonitor::State::Stopped)telemetry.monitor.start();
}
void updateOverlayState(){
    if(!overlayState)return;
    std::wstring text=!overlay.visible()?L"Overlay désactivé.":overlay.excludedFromCapture()?L"Overlay actif : invisible pour la capture, les LED et les captures d'écran.":L"Overlay actif. Ce Windows ne permet pas de l'exclure de la capture : il est placé hors des zones lues par les LED.";
    switch(telemetry.monitor.state()){
    case nl::FrameMonitor::State::Running:text+=L"\nFPS du jeu : mesure active.";break;
    case nl::FrameMonitor::State::NeedsAdmin:text+=L"\nFPS du jeu : relance Nullight en administrateur.";break;
    case nl::FrameMonitor::State::Failed:text+=L"\nFPS du jeu : service de suivi Windows indisponible.";break;
    default:break;
    }
    nl::ui::setText(overlayState,text.c_str());
}
void saveOverlaySettings(){
    const auto path=iniPath();
    WritePrivateProfileStringW(L"Nullight",L"overlay",checked(overlayToggle)?L"1":L"0",path.c_str());
    WritePrivateProfileStringW(L"Nullight",L"overlayMonitor",std::to_wstring(selection(overlayMonitorControl)).c_str(),path.c_str());
    WritePrivateProfileStringW(L"Nullight",L"overlayCorner",std::to_wstring(selection(overlayCornerControl)).c_str(),path.c_str());
    WritePrivateProfileStringW(L"Nullight",L"closeToTray",checked(trayToggle)?L"1":L"0",path.c_str());
}
void applyOverlay(){
    if(!checked(overlayToggle)||screenList.empty()){overlay.hide();syncMonitor();updateOverlayState();return;}
    int m=selection(overlayMonitorControl);if(m<0||size_t(m)>=screenList.size())m=0;
    const RECT r=screenList[m].desc.DesktopCoordinates;const int w=r.right-r.left,h=r.bottom-r.top;
    const int margin=MulDiv(16,int(GetDpiForSystem()),96);POINT inset{margin,margin};
    // Any screen size works: the inset follows the capture bands of the captured screen,
    // so the panel stays out of the LED zones even without capture exclusion.
    const auto& c=hasConfig?activeConfig:extraSettings;
    if(c.monitor==m){inset.x+=LONG((c.cropX+(1-2*c.cropX)*c.verticalDepth)*w);inset.y+=LONG((c.cropY+(1-2*c.cropY)*c.depth)*h);}
    int corner=selection(overlayCornerControl);if(corner<0||corner>3)corner=0;
    if(telemetry.monitor.state()==nl::FrameMonitor::State::Stopped)telemetry.monitor.start();
    overlay.show(r,corner,inset,[]{return telemetry.lines();});
    updateOverlayState();
}
// Lighting: fixed color and user effects (saved in Nullight.effects, UTF-8).
std::vector<nl::Effect> effects;int selectedEffect=0;nl::Color fixedColor{1,.78f,.55f};
HWND lightingButton=nullptr;
// Mode list: capture, the two lighting modes, then the test patterns.
int engineMode(int selectionIndex){return selectionIndex==0?0:selectionIndex==1?fixedColorMode:selectionIndex==2?effectMode:std::max(1,selectionIndex-2);}
std::filesystem::path effectsPath(){return directory()/L"Nullight.effects";}
void loadEffects(){
    std::ifstream in(effectsPath(),std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
    if(bytes.size()>=3&&bytes.compare(0,3,"\xEF\xBB\xBF")==0)bytes.erase(0,3);
    std::wstring text(bytes.size(),L'\0');text.resize(size_t(MultiByteToWideChar(CP_UTF8,0,bytes.data(),int(bytes.size()),text.data(),int(text.size()))));
    effects=nl::parseEffects(text);if(effects.empty())effects=nl::defaultEffects();
    selectedEffect=0;const auto chosen=setting(L"effect",L"");
    for(size_t i=0;i<effects.size();++i)if(effects[i].name==chosen)selectedEffect=int(i);
    nl::Color c{};if(nl::parseColorHex(setting(L"fixedColor",L"#FFC78C"),c))fixedColor=c;
}
void saveEffects(){
    const auto text=nl::serializeEffects(effects);
    std::string bytes(size_t(WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr)),'\0');
    WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),bytes.data(),int(bytes.size()),nullptr,nullptr);
    std::ofstream(effectsPath(),std::ios::binary)<<bytes;
    if(size_t(selectedEffect)<effects.size())WritePrivateProfileStringW(L"Nullight",L"effect",effects[size_t(selectedEffect)].name.c_str(),iniPath().c_str());
    WritePrivateProfileStringW(L"Nullight",L"fixedColor",nl::colorHex(fixedColor).c_str(),iniPath().c_str());
}
nl::Effect lightingEffect(int mode){
    if(mode==effectMode&&size_t(selectedEffect)<effects.size())return effects[size_t(selectedEffect)];
    nl::Effect fixed;fixed.name=L"Couleur fixe";fixed.colors={fixedColor};return fixed;
}
void updateLightingButton(){
    if(!lightingButton)return;
    nl::ui::setText(lightingButton,engineMode(selection(modeControl))==fixedColorMode?L"Couleur…":L"Effets…");
}
// The strip follows edits at once when it already shows lighting.
void applyLightingLive(){if(engine.running()&&lightingMode(activeMode))engine.setEffect(lightingEffect(activeMode));}
void chooseFixedColor(HWND owner){
    static COLORREF custom[16]{RGB(255,199,140),RGB(255,255,255),RGB(255,120,30),RGB(30,90,255),RGB(255,0,140),RGB(0,220,255),RGB(140,40,255),RGB(255,40,40)};
    CHOOSECOLORW dialog{};dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=owner;dialog.lpCustColors=custom;dialog.Flags=CC_FULLOPEN|CC_RGBINIT|CC_ANYCOLOR;
    dialog.rgbResult=RGB(int(fixedColor.r*255+.5f),int(fixedColor.g*255+.5f),int(fixedColor.b*255+.5f));
    if(!ChooseColorW(&dialog))return;
    fixedColor={GetRValue(dialog.rgbResult)/255.f,GetGValue(dialog.rgbResult)/255.f,GetBValue(dialog.rgbResult)/255.f};
    saveEffects();applyLightingLive();
}
void openEffects(HWND owner){
    // The strip previews what the editor shows; closing without "use" goes back to
    // the effect in use, found by name since the list may have changed.
    const std::wstring inUse=size_t(selectedEffect)<effects.size()?effects[size_t(selectedEffect)].name:L"";
    auto library=effects;int chosen=selectedEffect;
    const bool use=nl::editEffects(owner,hasConfig?activeConfig:readConfig(),library,chosen,
        [](const nl::Effect& e){if(engine.running()&&activeMode==effectMode)engine.setEffect(e);},
        [](const std::vector<nl::Effect>& saved){effects=saved;if(effects.empty())effects=nl::defaultEffects();
            selectedEffect=std::clamp(selectedEffect,0,int(effects.size())-1);saveEffects();});
    effects=library;if(effects.empty())effects=nl::defaultEffects();
    if(use)selectedEffect=chosen;
    else{selectedEffect=0;for(size_t i=0;i<effects.size();++i)if(effects[i].name==inUse){selectedEffect=int(i);break;}}
    selectedEffect=std::clamp(selectedEffect,0,int(effects.size())-1);saveEffects();
    if(use){
        SendMessageW(modeControl,CB_SETCURSEL,2,0);updateLightingButton();
        WritePrivateProfileStringW(L"Nullight",L"mode",L"2",iniPath().c_str());
        SendMessageW(owner,WM_COMMAND,MAKEWPARAM(101,BN_CLICKED),0);
    }else applyLightingLive();
}
RECT capturedMonitor(){
    const auto& c=hasConfig?activeConfig:extraSettings;
    if(size_t(c.monitor)<screenList.size())return screenList[size_t(c.monitor)].desc.DesktopCoordinates;
    return {0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
}
// Colors the LEDs currently emit (estimated), physical order, for the on-screen ring.
nl::ScreenMarkers::Ring liveRing(){
    nl::ScreenMarkers::Ring ring;if(!hasConfig)return ring;
    ring.points=nl::physicalPositions(activeConfig);
    const auto s=engine.snapshot();
    if(!engine.running()||s.colors.size()!=size_t(activeConfig.count())){ring.colors.assign(ring.points.size(),RGB(40,40,40));return ring;}
    auto c=activeConfig;c.order="RGB";
    neutralizeForMode(c,activeMode);
    const auto bytes=nl::encode(s.colors,c);ring.colors.resize(bytes.size()/3);
    for(size_t i=0;i<ring.colors.size();++i){const auto e=nl::estimateLedSrgb({bytes[i*3]/255.f,bytes[i*3+1]/255.f,bytes[i*3+2]/255.f},c);ring.colors[i]=RGB(int(e.r*255+.5f),int(e.g*255+.5f),int(e.b*255+.5f));}
    return ring;
}
void applyRing(){
    if(!checked(ringToggle)){screenMarkers.hideRing();return;}
    if(!screenMarkers.showRing(capturedMonitor(),liveRing)){
        SendMessageW(ringToggle,BM_SETCHECK,BST_UNCHECKED,0);
        throw std::runtime_error("Les pastilles demandent Windows 10 version 2004 ou plus recent : sans exclusion de la capture, elles changeraient la couleur des LED.");
    }
}
void addTrayIcon(HWND hwnd){
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=hwnd;data.uID=1;data.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;data.uCallbackMessage=trayMessage;
    data.hIcon=reinterpret_cast<HICON>(GetClassLongPtrW(hwnd,GCLP_HICON));wcscpy_s(data.szTip,L"Nullight");
    trayAdded=Shell_NotifyIconW(NIM_ADD,&data)!=FALSE;
    if(trayAdded){data.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&data);}
}
void removeTrayIcon(HWND hwnd){
    if(!trayAdded)return;
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=hwnd;data.uID=1;Shell_NotifyIconW(NIM_DELETE,&data);trayAdded=false;
}
void trayNotice(HWND hwnd,const wchar_t* title,const wchar_t* text){
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=hwnd;data.uID=1;data.uFlags=NIF_INFO;
    wcscpy_s(data.szInfoTitle,title);wcscpy_s(data.szInfo,text);data.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
    Shell_NotifyIconW(NIM_MODIFY,&data);
}
void restoreWindow(HWND hwnd){ShowWindow(hwnd,IsIconic(hwnd)?SW_RESTORE:SW_SHOW);SetForegroundWindow(hwnd);syncMonitor();}
void hideToTray(HWND hwnd){
    if(!trayAdded)addTrayIcon(hwnd);
    if(!trayAdded){ShowWindow(hwnd,SW_MINIMIZE);return;} // No notification area: minimize instead.
    ShowWindow(hwnd,SW_HIDE);syncMonitor();
    if(!trayHintShown){trayHintShown=true;trayNotice(hwnd,L"Nullight continue en arrière-plan",L"Les LED restent actives. Clic sur l'icône pour rouvrir, clic droit pour quitter.");}
}
void relaunchElevated(HWND hwnd){
    wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
    std::wstring parameters=L"--restart";if(engine.running())parameters+=L" --autostart";
    SHELLEXECUTEINFOW info{};info.cbSize=sizeof(info);info.fMask=SEE_MASK_NOASYNC;info.hwnd=hwnd;info.lpVerb=L"runas";info.lpFile=exe;info.lpParameters=parameters.c_str();info.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&info)){if(GetLastError()==ERROR_CANCELLED)return;throw std::runtime_error("Relance en administrateur impossible.");}
    DestroyWindow(hwnd); // The new instance waits until this one has released the LED port.
}
void showTrayMenu(HWND hwnd){
    HMENU menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,301,L"Ouvrir Nullight");SetMenuDefaultItem(menu,301,FALSE);
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(engine.running()?MF_GRAYED:0),302,L"Démarrer l'Ambilight");
    AppendMenuW(menu,MF_STRING|(engine.running()?0:MF_GRAYED),303,L"Arrêter et éteindre");
    AppendMenuW(menu,MF_STRING|(checked(overlayToggle)?MF_CHECKED:0),304,L"Overlay FPS en jeu");
    AppendMenuW(menu,MF_STRING|(checked(ringToggle)?MF_CHECKED:0),306,L"Pastilles LED à l'écran");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,305,L"Quitter Nullight");
    POINT cursor{};GetCursorPos(&cursor);SetForegroundWindow(hwnd);
    const int command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,cursor.x,cursor.y,0,hwnd,nullptr);
    DestroyMenu(menu);PostMessageW(hwnd,WM_NULL,0,0);
    switch(command){
    case 301:restoreWindow(hwnd);break;
    case 302:SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(101,BN_CLICKED),0);break;
    case 303:SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(102,BN_CLICKED),0);break;
    case 304:SendMessageW(overlayToggle,BM_SETCHECK,checked(overlayToggle)?BST_UNCHECKED:BST_CHECKED,0);saveOverlaySettings();applyOverlay();break;
    case 305:DestroyWindow(hwnd);break;
    case 306:SendMessageW(ringToggle,BM_SETCHECK,checked(ringToggle)?BST_UNCHECKED:BST_CHECKED,0);applyRing();break;
    default:break;
    }
}
#include "dashboard.inc"
// Hidden regression path: exercise the real page layout without showing a window,
// starting capture, injecting input or opening the physical LED output.
int verifyUILayout(HWND window){
    std::ofstream log(directory()/L"ui-layout-test.txt");
    auto screen=GetDC(nullptr);auto dc=CreateCompatibleDC(screen);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=1180;info.bmiHeader.biHeight=-790;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;auto bitmap=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&pixels,nullptr,0);auto previous=SelectObject(dc,bitmap);int errors=0;
    auto utf8=[](const std::wstring& w){int n=WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),nullptr,0,nullptr,nullptr);std::string v(size_t(n),'\0');WideCharToMultiByte(CP_UTF8,0,w.data(),int(w.size()),v.data(),n,nullptr,nullptr);return v;};
    // Longest texts these fields show at run time, so the fit check covers them.
    nl::ui::setText(statusWindow,L"Capture en pause : contrôleur déconnecté\nBandes : haut/bas 13 % · côtés 12 %\nAdalight : trames USB envoyées\nPlafond USB : 34.9 trames/s\nImages : 30.1/s · LED : 34.2/s\nCapture CPU : 0.2 ms\nReconnexions : 12");
    nl::ui::setText(telemetryText,L"CarXStreet  ·  mesure pilote\nFPS  144    1 % bas  98\nTemps d'image  6,9 ms\nÉcran  144 images/s\nCapture  30/s    LED  35/s");
    nl::ui::setText(overlayState,L"Overlay actif. Ce Windows ne permet pas de l'exclure de la capture : il est placé hors des zones lues par les LED.\nFPS du jeu : relance Nullight en administrateur.");
    nl::ui::setText(previewDetail,L"Gauche • LED physique 86 • sa zone est encadrée sur l'écran");
    for(int pass=0;pass<4;++pass)for(int p=0;p<6;++p){
        showPage(p);layoutSidebar((pass%2)!=0);std::vector<std::pair<HWND,RECT>> visible;
        for(auto [child,logical]:contentControls){
            if(!(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE))continue;
            RECT r{};GetWindowRect(child,&r);MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&r),2);wchar_t cls[64]{};GetClassNameW(child,cls,64);
            if(_wcsicmp(cls,L"NullightChoice")==0&&(r.bottom-r.top!=nl::ui::choiceHeight||SendMessageW(child,CB_GETDROPPEDSTATE,0,0))){log<<"Invalid closed choice height/state, page "<<p<<"\n";++errors;}
            if(r.left<0||r.top<0||r.right>1180||r.bottom>790){log<<"Control outside client, page "<<p<<"\n";++errors;}
            for(auto [other,rect]:visible){RECT intersection{};if(IntersectRect(&intersection,&rect,&r)){log<<"Overlapping controls, page "<<p<<": "<<GetDlgCtrlID(child)<<" / "<<GetDlgCtrlID(other)<<"\n";++errors;}}
            visible.push_back({child,r});
        }
        for(const auto& problem:nl::ui::textOverflows(window)){log<<"Text overflow, page "<<p<<(pass%2?" (sidebar open)":"")<<": "<<utf8(problem)<<"\n";++errors;}
        paintDashboard(dc,1180,790);nl::ui::publishSurface(window,dc,1180,790);if(p==0)paintColorStrip(dc);
        for(auto child=GetWindow(window,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))if(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE){RECT r{};GetWindowRect(child,&r);MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&r),2);int saved=SaveDC(dc);SetViewportOrgEx(dc,r.left,r.top,nullptr);SendMessageW(child,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_CHILDREN);RestoreDC(dc,saved);}
        if(pass<2&&(p==0||p==1||p==3)){GdiFlush();BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);file.bfSize=file.bfOffBits+1180*790*4;std::ofstream image(directory()/(L"ui-page-"+std::to_wstring(p)+(pass?L"-expanded.bmp":L"-collapsed.bmp")),std::ios::binary);image.write(reinterpret_cast<char*>(&file),sizeof(file));image.write(reinterpret_cast<char*>(&info.bmiHeader),sizeof(info.bmiHeader));image.write(static_cast<char*>(pixels),1180*790*4);}
    }
    for(const auto& problem:nl::editorTextOverflows(window,hasConfig?activeConfig:nl::Config{})){log<<"Text overflow, editor "<<utf8(problem)<<"\n";++errors;}
    for(const auto& problem:nl::effectsEditorTextOverflows(window,hasConfig?activeConfig:nl::Config{})){log<<"Text overflow, editor "<<utf8(problem)<<"\n";++errors;}
    log<<"Layout errors: "<<errors<<". 24 page/sidebar combinations and 5 editors (with the effects editor); offscreen rendering only.\n";
    SelectObject(dc,previous);DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(nullptr,screen);return errors?1:0;
}
bool visualTimersRunning=false;
// The preview follows a lighting effect at 30 images per second; screen capture keeps 10.
UINT previewInterval(){return engine.running()&&lightingMode(activeMode)?33:100;}
void syncVisualTimers(HWND window,bool active){
    if(active==visualTimersRunning)return;visualTimersRunning=active;
    if(active){SetTimer(window,1,500,nullptr);SetTimer(window,2,previewInterval(),nullptr);SetTimer(window,3,125,nullptr);InvalidateRect(window,nullptr,FALSE);nl::ui::repaintChildren(window);}
    else for(UINT_PTR id:{1,2,3})KillTimer(window,id);
}
void renderMainFrame(HWND window,HDC buffer){
    RECT r{};GetClientRect(window,&r);if(!backdropDC)backdropDC=CreateCompatibleDC(buffer);
    if(!backdrop||backdropPage!=page||backdropWidth!=r.right||backdropHeight!=r.bottom){
        if(backdrop)DeleteObject(backdrop);backdrop=CreateCompatibleBitmap(buffer,r.right,r.bottom);
        auto previous=SelectObject(backdropDC,backdrop);paintDashboard(backdropDC,r.right,r.bottom);SelectObject(backdropDC,previous);
        backdropPage=page;backdropWidth=r.right;backdropHeight=r.bottom;
    }
    auto previous=SelectObject(backdropDC,backdrop);BitBlt(buffer,0,0,r.right,r.bottom,backdropDC,0,0,SRCCOPY);SelectObject(backdropDC,previous);
    nl::ui::publishSurface(window,buffer,r.right,r.bottom);if(page==0)paintColorStrip(buffer);
}
LRESULT CALLBACK windowProc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    try {
        if(message==trayMessage){
            const UINT event=LOWORD(lp);
            if(event==NIN_SELECT||event==NIN_KEYSELECT||event==WM_LBUTTONDBLCLK)restoreWindow(hwnd);
            else if(event==WM_CONTEXTMENU)showTrayMenu(hwnd);
            return 0;
        }
        if(taskbarCreatedMessage&&message==taskbarCreatedMessage){if(trayAdded){trayAdded=false;addTrayIcon(hwnd);}return 0;}
        if(showWindowMessage&&message==showWindowMessage){restoreWindow(hwnd);return 0;}
        switch(message) {
        case WM_CREATE: {
            mainWindow=hwnd;
            createInterface();
            refreshScreens();
            try {
                extraSettings.verticalDepth=std::stof(setting(L"verticalDepth",L"0.08"));
                extraSettings.captureFps=std::stoi(setting(L"captureFps",L"30"));
                extraSettings.averaging=std::stoi(setting(L"averaging",L"0"));
                extraSettings.saturation=std::stof(setting(L"saturation",L"1"));
                extraSettings.whiteCompensation=std::stof(setting(L"whiteCompensation",L"0"));
                extraSettings.contrastStrength=std::stof(setting(L"contrastStrength",L"0"));
                // Colorimetric LED rendering is on by default, including for older settings files.
                extraSettings.ledProfile=std::stoi(setting(L"ledProfile",L"1"));
                extraSettings.ledCorrection=std::stof(setting(L"ledCorrection",L"1"));
                extraSettings.vibrance=std::stof(setting(L"vibrance",L"0.4"));
                extraSettings.dominance=std::stof(setting(L"dominance",L"0.3"));
                extraSettings.channelGamma={std::stof(setting(L"gammaR",L"1")),std::stof(setting(L"gammaG",L"1")),std::stof(setting(L"gammaB",L"1"))};
                if(std::stof(setting(L"customZones",L"0"))!=0)extraSettings.customZones=nl::readZones((directory()/L"Nullight.zones").wstring());
                if(std::stoi(setting(L"freePositions",L"0"))!=0)extraSettings.ledPositions=nl::readPositions((directory()/L"Nullight.positions").wstring());
                activeConfig=readConfig();hasConfig=true;
            } catch(const std::exception& e) {
                extraSettings={};
                nl::ui::setText(statusWindow,(L"Parametres avances invalides : valeurs neutres chargees en memoire. Fichiers preserves.\n"+wide(e.what())).c_str());
            }
            for(int i:{0,1,2,3,4,5,6,16,17})EnableWindow(fields[i].control,extraSettings.customZones.empty());
            showPage(0);syncVisualTimers(hwnd,nl::ui::foregroundVisible(hwnd));return 0;
        }
        case WM_ACTIVATE:syncVisualTimers(hwnd,LOWORD(wp)!=WA_INACTIVE&&!IsIconic(hwnd));break;
        case WM_SIZE:case WM_SHOWWINDOW:syncVisualTimers(hwnd,nl::ui::foregroundVisible(hwnd));break;
        case WM_CLOSE:screenMarkers.hideZone();if(checked(trayToggle)){hideToTray(hwnd);return 0;}break;
        case WM_DISPLAYCHANGE:if(interfaceReady){refreshScreens();applyOverlay();screenMarkers.hideZone();if(screenMarkers.ringVisible()){screenMarkers.hideRing();applyRing();}}break;
        case WM_COMMAND:
            if(LOWORD(wp)==112&&HIWORD(wp)==BN_CLICKED){nl::ui::setMotionEnabled(SendMessageW(reinterpret_cast<HWND>(lp),BM_GETCHECK,0,0)==BST_CHECKED);WritePrivateProfileStringW(L"Nullight",L"animatedTheme",nl::ui::motionEnabled()?L"1":L"0",iniPath().c_str());return 0;}
            if(LOWORD(wp)==111&&HIWORD(wp)==BN_CLICKED){bool on=SendMessageW(previewTransitions,BM_GETCHECK,0,0)==BST_CHECKED;nl::ui::setText(previewAfterLabel,on?L"En transition":L"Après réglages");nl::ui::setText(previewDetail,on?L"Transitions visibles : les deux lignes peuvent différer dans le temps.":L"Même image sur les deux lignes · clique une case pour voir sa LED.");RECT r=contentRect(previewArea());InvalidateRect(hwnd,&r,FALSE);return 0;}
            if(LOWORD(wp)==115&&HIWORD(wp)==CBN_SELCHANGE){updateLightingButton();WritePrivateProfileStringW(L"Nullight",L"mode",std::to_wstring(selection(modeControl)).c_str(),iniPath().c_str());return 0;}
            if(LOWORD(wp)==114&&HIWORD(wp)==BN_CLICKED){if(engineMode(selection(modeControl))==fixedColorMode)chooseFixedColor(hwnd);else openEffects(hwnd);return 0;}
            if(LOWORD(wp)==113&&HIWORD(wp)==CBN_SELCHANGE){
                WritePrivateProfileStringW(L"Nullight",L"previewShape",std::to_wstring(selection(previewShape)).c_str(),iniPath().c_str());
                applyPreviewShape();return 0;
            }
            if(LOWORD(wp)==IDCANCEL&&lp==0){screenMarkers.hideZone();previewSelected=-1;RECT r=contentRect(previewArea());InvalidateRect(hwnd,&r,FALSE);return 0;} // Escape.
            if(HIWORD(wp)==BN_CLICKED&&LOWORD(wp)>=200&&LOWORD(wp)<=205){showPage(LOWORD(wp)-200);return 0;}
            if((LOWORD(wp)==120&&HIWORD(wp)==BN_CLICKED)||((LOWORD(wp)==121||LOWORD(wp)==122)&&HIWORD(wp)==CBN_SELCHANGE)){if(interfaceReady){saveOverlaySettings();applyOverlay();}return 0;}
            if(LOWORD(wp)==123&&HIWORD(wp)==BN_CLICKED){relaunchElevated(hwnd);return 0;}
            if(LOWORD(wp)==124&&HIWORD(wp)==BN_CLICKED){if(interfaceReady)saveOverlaySettings();return 0;}
            if(LOWORD(wp)==125&&HIWORD(wp)==BN_CLICKED){applyRing();return 0;}
            if(LOWORD(wp)==126&&HIWORD(wp)==BN_CLICKED){ // Takes effect at once when the Ambilight runs.
                if(engine.running()&&activeMode==0)SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(101,BN_CLICKED),0);else if(interfaceReady)saveSettings();
                return 0;
            }
            if(HIWORD(wp)==BN_CLICKED)switch(LOWORD(wp)) {
                case 101: {auto c=readConfig();saveSettings();const int mode=engineMode(selection(modeControl));engine.setEffect(lightingEffect(mode));engine.start(c,mode);activeMode=mode;if(visualTimersRunning)SetTimer(hwnd,2,previewInterval(),nullptr);activeConfig=c;hasConfig=true;refreshSummary();showPage(0);return 0;}
                case 102: {screenMarkers.hideZone();previewSelected=-1;engine.stop();nl::ui::setText(statusWindow,engine.snapshot().output.c_str());refreshSummary();InvalidateRect(hwnd,nullptr,FALSE);return 0;}
                case 103: exportReport();return 0;
                case 105: showPattern();return 0;
                case 110: MessageBoxW(hwnd,L"Une case correspond à une LED.\n\nSur ton écran : la couleur moyenne de sa zone.\nAprès réglages : la même image avec gamma, luminosité et calibration. Une différence de clarté est normale.\n\nVoir le lissage : ajoute les transitions réelles ; le bas peut alors garder brièvement une ancienne teinte. Laisse cette case décochée pour comparer les réglages.\n\nLes flèches indiquent l'ordre de lecture des cases, pas le sens du câble :\nHaut : gauche vers droite ; Droite : haut vers bas ;\nBas : droite vers gauche ; Gauche : bas vers haut.\n\nAvec des LED déplacées, les cases sont regroupées selon leur côté le plus proche, puis triées dans cet ordre. Clique une case pour voir son numéro physique.",L"Lire les couleurs et les flèches",MB_OK|MB_ICONINFORMATION);return 0;
                case 106: {auto config=readConfig();engine.stop();if(nl::editLayout(hwnd,config,(directory()/L"profiles").wstring()))updateEditedConfig(config);else nl::ui::setText(statusWindow,L"Editeur ferme. Capture arretee ; cliquez sur Demarrer pour reprendre.");return 0;}
                case 107: {auto config=readConfig();engine.stop();if(nl::editColors(hwnd,config))updateEditedConfig(config);else nl::ui::setText(statusWindow,L"Editeur ferme. Capture arretee ; cliquez sur Demarrer pour reprendre.");return 0;}
                case 108: {auto config=readConfig();engine.stop();if(nl::editPerformance(hwnd,config))updateEditedConfig(config);else nl::ui::setText(statusWindow,L"Editeur ferme. Capture arretee ; cliquez sur Demarrer pour reprendre.");return 0;}
                case 109: {auto config=readConfig();engine.stop();if(nl::editDepth(hwnd,config))updateEditedConfig(config);else nl::ui::setText(statusWindow,L"Editeur ferme. Capture arretee ; cliquez sur Demarrer pour reprendre.");return 0;}
                case 104: {
                    refreshScreens();auto h=fields[19].control;auto selected=textOf(h);
                    SendMessageW(h,CB_RESETCONTENT,0,0);
                    for(const auto& port:nl::serialPorts())SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(port.c_str()));
                    nl::ui::setText(h,selected.c_str());return 0;
                }
            }break;
        case WM_LBUTTONDOWN: {
            int x=int(short(LOWORD(lp))),y=int(short(HIWORD(lp)));if(!sidebarOpen)x=232+MulDiv(x-96,920,1056);
            const int rawX=int(short(LOWORD(lp)));
            const RECT area=previewArea();
            if(page==0&&hasConfig&&x>=area.left&&x<area.right&&y>=(screenShapedPreview()?area.top:330)&&y<area.bottom){
                auto walk=nl::screenWalk(activeConfig);int edge=0;size_t led=0;
                if(screenShapedPreview()){
                    const int hit=screenPreviewHit(rawX,y);
                    // Click beside the LEDs, or on the LED already shown: remove the outline.
                    if(hit<0||(screenMarkers.zoneLed()==hit+1&&previewSelected==hit)){screenMarkers.hideZone();previewSelected=-1;RECT r=contentRect(area);InvalidateRect(hwnd,&r,FALSE);return 0;}
                    led=size_t(hit);previewSelected=hit;
                    RECT r=contentRect(area);InvalidateRect(hwnd,&r,FALSE);
                    for(int e=0;e<4;++e)if(std::find(walk[e].begin(),walk[e].end(),led)!=walk[e].end())edge=e;
                }else{
                    size_t zone=size_t((x-405)*activeConfig.count()/407);size_t local=zone;int counts[]{int(walk[0].size()),int(walk[1].size()),int(walk[2].size()),int(walk[3].size())};
                    while(edge<3&&local>=size_t(counts[edge])){local-=size_t(counts[edge]);++edge;}
                    led=walk[edge][local];
                    if(screenMarkers.zoneLed()==int(led)+1){screenMarkers.hideZone();nl::ui::setText(previewDetail,L"Cadre retiré · clique une case pour voir sa LED.");return 0;}
                }
                const wchar_t* sides[]{L"Haut",L"Droite",L"Bas",L"Gauche"};
                // Outline on the real screen the part of the image this LED reads, for 4 s.
                // With black bars, the LED reads its zone mapped inside the picture.
                const auto ledZone=nl::mapToContent(std::vector<nl::Zone>{nl::physicalZones(activeConfig)[led]},engine.snapshot().content)[0];
                const bool shown=screenMarkers.showZone(capturedMonitor(),ledZone,int(led)+1,4);
                auto detail=std::wstring(sides[edge])+L" • LED physique "+std::to_wstring(led+1)+(shown?L" • sa zone est encadrée sur l'écran":screenShapedPreview()?L" • zone à gauche, LED à droite":L" • même zone sur les deux lignes");
                nl::ui::setText(previewDetail,detail.c_str());return 0;
            }break;
        }
        case WM_TIMER: {
            screenMarkers.expireZone(); // Second path for the 4 s zone outline.
            if(!nl::ui::foregroundVisible(hwnd))return 0;
            if(wp==3){updateSidebar();if(nl::ui::animate(hwnd)){backdropPage=-1;InvalidateRect(hwnd,nullptr,FALSE);nl::ui::repaintChildren(hwnd);}return 0;}
            if(wp==2){if(page==0&&engine.running()){
                static uint64_t lastFrame=~uint64_t(0),lastSend=~uint64_t(0);auto [frame,send]=engine.revisions();bool transitions=SendMessageW(previewTransitions,BM_GETCHECK,0,0)==BST_CHECKED;
                if(frame!=lastFrame||(transitions&&send!=lastSend)){lastFrame=frame;lastSend=send;RECT preview=contentRect(previewArea());InvalidateRect(hwnd,&preview,FALSE);}
            }return 0;}
            if(page==4&&telemetryText){std::wstring live;for(const auto& line:telemetry.lines())live+=line+L"\n";nl::ui::setText(telemetryText,live.c_str());updateOverlayState();}
            if(!engine.running()||IsIconic(hwnd)) return 0;
            static uint64_t previousFrames=0,previousSends=0;static auto previous=steady_clock::now();
            const auto now=steady_clock::now();const auto s=engine.snapshot();const double dt=duration<double>(now-previous).count();
            const auto frames=s.frames>=previousFrames?s.frames-previousFrames:0;
            const auto sends=s.sends>=previousSends?s.sends-previousSends:0;
            // One short fact per line for the side card.
            std::wostringstream text;text<<s.capture<<L"\n"<<s.output<<std::fixed<<std::setprecision(1);
            if(hasConfig&&activeConfig.protocol==2)text<<L"\nPlafond USB : "<<std::min(double(activeConfig.fps),nl::serialMaxFps(activeConfig.count(),activeConfig.baud)*.8)<<L" trames/s";
            text<<L"\nImages : "<<frames/std::max(.001,dt)<<L"/s · LED : "<<sends/std::max(.001,dt)<<L"/s\nCapture CPU : "<<s.captureMs<<L" ms\nReconnexions : "<<s.reconnects;
            nl::ui::setText(statusWindow,text.str().c_str());previousFrames=s.frames;previousSends=s.sends;previous=now;

            // No live desktop thumbnail: avoid extra readbacks and rendering during games.
            return 0;
        }
        case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:return nl::ui::color(message,wp,lp);
        case WM_DRAWITEM:nl::ui::drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};auto dc=BeginPaint(hwnd,&ps);RECT r{};GetClientRect(hwnd,&r);
            const RECT area=previewArea();
            if(backdrop&&backdropPage==page&&page==0&&ps.rcPaint.left>=contentX(area.left)&&ps.rcPaint.top>=area.top&&ps.rcPaint.right<=contentX(area.right)&&ps.rcPaint.bottom<=area.bottom){
                // Compose the strip off screen, then copy it in one step: no visible erase.
                const int sx=contentX(area.left),sy=area.top,sw=contentX(area.right)-sx,sh=area.bottom-area.top;
                auto buffer=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,sw,sh);auto oldBitmap=SelectObject(buffer,bitmap);
                auto mem=CreateCompatibleDC(dc);auto old=SelectObject(mem,backdrop);BitBlt(buffer,0,0,sw,sh,mem,sx,sy,SRCCOPY);SelectObject(mem,old);DeleteDC(mem);
                SetViewportOrgEx(buffer,-sx,-sy,nullptr);paintColorStrip(buffer);SetViewportOrgEx(buffer,0,0,nullptr);
                BitBlt(dc,sx,sy,sw,sh,buffer,0,0,SRCCOPY);SelectObject(buffer,oldBitmap);DeleteObject(bitmap);DeleteDC(buffer);
                EndPaint(hwnd,&ps);return 0;
            }
            nl::ui::bufferedPaint(hwnd,dc,renderMainFrame);EndPaint(hwnd,&ps);return 0;
        }
        case WM_DESTROY:screenMarkers.hideZone();screenMarkers.hideRing();overlay.hide();telemetry.monitor.stop();removeTrayIcon(hwnd);engine.stop();KillTimer(hwnd,1);KillTimer(hwnd,2);KillTimer(hwnd,3);nl::ui::releaseSurface(hwnd);DeleteObject(font);DeleteObject(titleFont);if(backdrop)DeleteObject(backdrop);if(backdropDC)DeleteDC(backdropDC);PostQuitMessage(0);return 0;
        }
    }catch(const std::exception& e){
        const auto errorText=wide(e.what());
        if(statusWindow)nl::ui::setText(statusWindow,(L"Operation impossible.\n"+errorText).c_str());
        MessageBoxW(hwnd,errorText.c_str(),L"Nullight - reglage ou operation impossible",MB_OK|MB_ICONWARNING);
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}
}
// Test helper: a small Direct3D 11 (WARP) window presenting for a few seconds.
int presentForTest(HINSTANCE instance){
    WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=instance;wc.lpszClassName=L"NullightPresentTest";RegisterClassW(&wc);
    HWND window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"Nullight present test",WS_POPUP,0,0,64,64,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    ShowWindow(window,SW_SHOWNOACTIVATE);
    DXGI_SWAP_CHAIN_DESC desc{};desc.BufferDesc.Width=64;desc.BufferDesc.Height=64;desc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
    desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=2;desc.OutputWindow=window;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    nl::ComPtr<IDXGISwapChain> chain;nl::ComPtr<ID3D11Device> device;nl::ComPtr<ID3D11DeviceContext> context;
    if(FAILED(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&desc,&chain,&device,nullptr,&context)))return 1;
    const auto end=steady_clock::now()+seconds(4);
    while(steady_clock::now()<end){chain->Present(0,0);MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);std::this_thread::sleep_for(milliseconds(8));}
    DestroyWindow(window);return 0;
}
// Test: the ETW frame monitor sees another process's Present calls.
// Returns 77 (ctest "skipped") without administrator rights.
int testFrameMonitor(){
    std::ofstream log(directory()/L"frame-monitor-test.txt");
    nl::FrameMonitor monitor;const auto state=monitor.start();
    if(state==nl::FrameMonitor::State::NeedsAdmin){log<<"Skipped: administrator rights required for ETW.\n";return 77;}
    if(state!=nl::FrameMonitor::State::Running){log<<"ETW session could not start.\n";return 1;}
    wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
    std::wstring command=L"\""+std::wstring(exe)+L"\" --test-present";
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
    if(!CreateProcessW(exe,command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&child)){log<<"Child process failed.\n";return 1;}
    double best=0,kernel=0;int gaps=0;
    for(int i=0;i<40;++i){
        std::this_thread::sleep_for(milliseconds(100));
        const double fps=monitor.statsFor(child.dwProcessId,nl::FrameMonitor::Source::Api).fps;
        if(i>=10&&i<30&&fps<=0)++gaps; // While the child presents, the reading must never drop out.
        best=std::max(best,fps);kernel=std::max(kernel,monitor.statsFor(child.dwProcessId,nl::FrameMonitor::Source::Kernel).fps);
    }
    WaitForSingleObject(child.hProcess,10000);DWORD code=1;GetExitCodeProcess(child.hProcess,&code);CloseHandle(child.hProcess);CloseHandle(child.hThread);
    monitor.stop();
    log<<"Child exit code "<<code<<", DXGI FPS "<<best<<", dropouts "<<gaps<<"/20, kernel (Vulkan/OpenGL path) FPS "<<kernel<<"\n";
    return code==0&&best>10&&gaps==0?0:1;
}
// Test: the overlay renders on the primary screen, ignores the mouse and asks to be
// excluded from capture. Writes the result next to the executable.
int testOverlay(HINSTANCE instance){
    std::ofstream log(directory()/L"overlay-test.txt");
    nl::ui::initialize();nl::Overlay::registerClass(instance);
    RECT screen{0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    nl::Overlay panel;
    panel.show(screen,nl::Overlay::BottomRight,{40,40},[]{return std::vector<std::wstring>{L"jeu-test",L"FPS  144    1 % bas  98",L"Temps d'image  6,9 ms"};});
    for(int i=0;i<10;++i){MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);std::this_thread::sleep_for(milliseconds(20));}
    RECT r{};const bool shown=panel.visible()&&GetWindowRect(panel.window(),&r)&&r.right-r.left>80&&r.bottom-r.top>40;
    const LONG_PTR ex=shown?GetWindowLongPtrW(panel.window(),GWL_EXSTYLE):0;
    const bool clickThrough=(ex&WS_EX_TRANSPARENT)&&(ex&WS_EX_NOACTIVATE)&&(ex&WS_EX_TOPMOST);
    const bool inside=shown&&r.right<=screen.right-40&&r.bottom<=screen.bottom-40&&r.left>=0&&r.top>=0;
    DWORD affinity=0;if(shown)GetWindowDisplayAffinity(panel.window(),&affinity);
    log<<"Visible "<<shown<<", size "<<(r.right-r.left)<<"x"<<(r.bottom-r.top)<<", click-through "<<clickThrough<<", inside inset "<<inside<<", excluded from capture "<<panel.excludedFromCapture()<<" (affinity "<<affinity<<")\n";
    panel.hide();
    return shown&&clickThrough&&inside&&!panel.visible()?0:1;
}
// Test: picture loading through WIC, the LED zone outline and the LED ring windows.
int testPreviewTools(HINSTANCE instance){
    std::ofstream log(directory()/L"preview-test.txt");int failures=0;
    // 3 x 2 BMP, 24-bit, bottom-up rows padded to 4 bytes.
    const uint32_t expected[6]{0xFF0000,0x00FF00,0x0000FF,0x808080,0xFFFF00,0x102030};
    std::vector<uint8_t> bmp(54+2*12,0);auto put=[&](size_t at,uint32_t v,int n){for(int i=0;i<n;++i)bmp[at+i]=uint8_t(v>>(8*i));};
    bmp[0]='B';bmp[1]='M';put(2,uint32_t(bmp.size()),4);put(10,54,4);put(14,40,4);put(18,3,4);put(22,2,4);put(26,1,2);put(28,24,2);put(34,24,4);
    for(int y=0;y<2;++y)for(int x=0;x<3;++x){const uint32_t p=expected[(1-y)*3+x];const size_t at=54+size_t(y)*12+size_t(x)*3;bmp[at]=uint8_t(p);bmp[at+1]=uint8_t(p>>8);bmp[at+2]=uint8_t(p>>16);}
    const auto file=std::filesystem::temp_directory_path()/L"nullight-preview-test.bmp";
    {std::ofstream out(file,std::ios::binary);out.write(reinterpret_cast<const char*>(bmp.data()),std::streamsize(bmp.size()));}
    try{
        const auto image=nl::loadReferenceImage(file.wstring());bool same=image.width==3&&image.height==2;
        for(int i=0;same&&i<6;++i)same=image.pixels[size_t(i)]==expected[i];
        log<<"Picture load "<<(same?"ok":"wrong pixels")<<"; ";if(!same)++failures;
    }catch(const std::exception& e){log<<"Picture load failed: "<<e.what()<<"; ";++failures;}
    std::filesystem::remove(file);
    nl::ui::initialize();nl::ScreenMarkers::registerClass(instance);nl::ScreenMarkers guides;
    const RECT screen{0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    nl::Config frame;frame.top=27;frame.right=17;frame.bottom=25;frame.left=17;
    const bool zone=guides.showZone(screen,nl::physicalZones(frame)[5],6,0);
    const bool ring=guides.showRing(screen,[&]{nl::ScreenMarkers::Ring r;r.points=nl::physicalPositions(frame);r.colors.assign(r.points.size(),RGB(255,128,0));return r;});
    for(int i=0;i<10;++i){MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);std::this_thread::sleep_for(milliseconds(20));}
    auto excluded=[](HWND w){DWORD a=0;return w&&GetWindowDisplayAffinity(w,&a)&&a==0x11&&(GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TRANSPARENT);};
    bool ringOk=ring;for(int side=0;side<4;++side)ringOk=ringOk&&excluded(guides.ringWindow(side));
    RECT zoneRect{};const bool zoneOk=zone&&excluded(guides.zoneWindow())&&GetWindowRect(guides.zoneWindow(),&zoneRect)&&zoneRect.right>zoneRect.left;
    log<<"zone outline "<<(zoneOk?"ok":"missing")<<" ("<<(zoneRect.right-zoneRect.left)<<"x"<<(zoneRect.bottom-zoneRect.top)<<"), LED ring "<<(ringOk?"ok, 4 strips excluded from capture":"missing")<<"\n";
    guides.hideZone();guides.hideRing();
    // A timed outline must disappear on its own (window timer), and expireZone() must
    // remove it too when called after the delay.
    guides.showZone(screen,nl::physicalZones(frame)[3],4,1);
    for(int i=0;i<70&&guides.zoneVisible();++i){MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);std::this_thread::sleep_for(milliseconds(20));}
    const bool timerHides=!guides.zoneVisible();
    guides.showZone(screen,nl::physicalZones(frame)[3],4,1);std::this_thread::sleep_for(milliseconds(1100));guides.expireZone();
    const bool expireHides=!guides.zoneVisible();
    log<<"Timed outline: window timer "<<(timerHides?"hides it":"FAILED")<<", backup expiry "<<(expireHides?"hides it":"FAILED")<<"\n";
    return failures==0&&zoneOk&&ringOk&&timerHides&&expireHides?0:1;
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show) {
    nl::disablePowerThrottling();
    if(std::wstring(args)==L"--test-preview-tools")return testPreviewTools(instance);
    if(std::wstring(args)==L"--test-overlay")return testOverlay(instance);
    if(std::wstring(args)==L"--test-present")return presentForTest(instance);
    if(std::wstring(args)==L"--test-frame-monitor")return testFrameMonitor();
    if(std::wstring(args)==L"--test-startup-failure") {
        Engine test;nl::Config config;config.protocol=2;config.serial=L"COM987654";
        bool rejected=false;
        try{test.start(config,1);}catch(const std::exception& e){rejected=std::string(e.what()).find("COM987654")!=std::string::npos;}
        return rejected&&!test.running()&&test.snapshot().frames==0?0:1;
    }
    if(std::wstring(args)==L"--test-stop-blackout") {
        Engine test;nl::Config config;test.start(config,1);
        const auto deadline=steady_clock::now()+seconds(3);
        while(test.snapshot().sends==0&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(10));
        const auto before=test.snapshot();test.stop();const auto after=test.snapshot();
        if(before.sends==0||after.colors.size()!=size_t(config.count())||test.running())return 1;
        for(const auto& c:after.colors)if(c.r!=0||c.g!=0||c.b!=0)return 1;
        return after.output==L"Simulation arrêtée"?0:1;
    }
    if(std::wstring(args)==L"--test-lighting") {
        // Fixed red reaches every LED; a running effect follows live edits and moves.
        Engine test;nl::Config config;config.protocol=0;config.smoothMs=0;
        nl::Effect red;red.colors={{1,0,0}};test.setEffect(red);test.start(config,fixedColorMode);
        const auto deadline=steady_clock::now()+seconds(3);
        auto lit=[&]{const auto s=test.snapshot();if(s.colors.size()!=size_t(config.count()))return false;for(const auto& c:s.colors)if(c.r<.9f||c.g>.05f||c.b>.05f)return false;return true;};
        while(!lit()&&steady_clock::now()<deadline)std::this_thread::sleep_for(milliseconds(10));
        if(!lit()||test.snapshot().capture!=L"Éclairage : couleur fixe"){test.stop();return 1;}
        test.stop();
        nl::Effect rainbow;rainbow.name=L"Test";rainbow.type=nl::EffectRainbow;rainbow.speed=5;test.setEffect(rainbow);test.start(config,effectMode);
        std::this_thread::sleep_for(milliseconds(300));const auto first=test.snapshot();
        std::this_thread::sleep_for(milliseconds(300));const auto second=test.snapshot();
        test.setEffect(red);std::this_thread::sleep_for(milliseconds(200));
        const bool moving=first.colors.size()==second.colors.size()&&!first.colors.empty()&&std::abs(first.colors[0].g-second.colors[0].g)+std::abs(first.colors[0].b-second.colors[0].b)+std::abs(first.colors[0].r-second.colors[0].r)>.01f;
        const bool followed=lit();test.stop();
        return moving&&followed&&first.capture==L"Éclairage : Test"?0:1;
    }
    SetThreadDescription(GetCurrentThread(),L"Nullight interface");
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    INITCOMMONCONTROLSEX common{sizeof(common),ICC_STANDARD_CLASSES};InitCommonControlsEx(&common);
    WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=instance;wc.lpszClassName=L"NullightWindow";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    RegisterClassW(&wc);
    nl::Overlay::registerClass(instance);
    nl::ScreenMarkers::registerClass(instance);
    const std::wstring arguments=args;
    const bool testRun=arguments.rfind(L"--test-",0)==0;
    showWindowMessage=RegisterWindowMessageW(L"NullightShowWindow");
    taskbarCreatedMessage=RegisterWindowMessageW(L"TaskbarCreated");
    // Single instance: a second launch brings the running one back (it may sit in the
    // notification area). An elevated restart waits for the previous instance to exit.
    HANDLE instanceLock=nullptr;
    if(!testRun){
        instanceLock=CreateMutexW(nullptr,TRUE,L"Local\\NullightSingleInstance");
        if(instanceLock&&GetLastError()==ERROR_ALREADY_EXISTS){
            if(arguments.find(L"--restart")!=std::wstring::npos){
                const auto wait=WaitForSingleObject(instanceLock,15000);
                if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return 0;
            }else{
                if(HWND running=FindWindowW(L"NullightWindow",nullptr))PostMessageW(running,showWindowMessage,0,0);
                return 0;
            }
        }
    }
    WNDCLASSW pattern{};pattern.hInstance=instance;pattern.lpfnWndProc=patternProc;pattern.lpszClassName=L"NullightPattern";pattern.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&pattern);
    RECT size{0,0,1180,790};AdjustWindowRect(&size,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,FALSE);
    const auto window=CreateWindowExW(WS_EX_COMPOSITED,wc.lpszClassName,L"Nullight " NULLIGHT_VERSION_W L" - Ambiance en jeu",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,size.right-size.left,size.bottom-size.top,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    if(std::wstring(args)==L"--test-background-work"){
        nl::Config config;config.protocol=0;engine.start(config,1);std::this_thread::sleep_for(milliseconds(100));auto before=engine.snapshot();
        syncVisualTimers(window,false);auto allocations=nl::ui::bufferAllocations();
        for(int i=0;i<100;++i)for(WPARAM timer:{1,2,3})SendMessageW(window,WM_TIMER,timer,0);
        std::this_thread::sleep_for(milliseconds(150));auto after=engine.snapshot();
        bool ok=!visualTimersRunning&&nl::ui::bufferAllocations()==allocations&&after.frames>before.frames&&after.sends>before.sends&&engine.running();
        engine.stop();DestroyWindow(window);return ok?0:1;
    }
    if(std::wstring(args)==L"--test-ui-layout"){int result=verifyUILayout(window);DestroyWindow(window);return result;}
    ChangeWindowMessageFilterEx(window,showWindowMessage,MSGFLT_ALLOW,nullptr); // Reachable from a non-elevated launch.
    ShowWindow(window,show);
    addTrayIcon(window);
    interfaceReady=true;
    applyOverlay();
    if(arguments.find(L"--autostart")!=std::wstring::npos)PostMessageW(window,WM_COMMAND,MAKEWPARAM(101,BN_CLICKED),0);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    if(instanceLock){ReleaseMutex(instanceLock);CloseHandle(instanceLock);}
    return int(msg.wParam);
}
