#include "editors.h"
#include "ui.h"
#include "capture.h"
#include "calibration.h"
#include "image.h"
#include "markers.h"
#include <memory>
#include <commdlg.h>
#include <commctrl.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <sstream>
#include <iomanip>

namespace nl { namespace {
std::wstring valueText(float value){std::wostringstream text;text<<std::setprecision(5)<<value;return text.str();}
std::wstring errorText(const std::exception& e){int n=MultiByteToWideChar(CP_UTF8,0,e.what(),-1,nullptr,0);std::wstring v(n,0);MultiByteToWideChar(CP_UTF8,0,e.what(),-1,v.data(),n);return v;}
struct Editor {
    Config config;bool done=false,accepted=false,color=false,pick=false,performance=false,depth=false;
    HWND window=nullptr,owner=nullptr,summary=nullptr,side=nullptr,position=nullptr,direction=nullptr;
    HWND averagingChoice[2]{};
    HWND ledChoice=nullptr;
    HFONT font=nullptr;
    std::vector<HWND> inputs;
    HWND zoneInputs[4]{};
    int selected=0;
    std::wstring profiles;
    HWND details=nullptr,background=nullptr,testStatus=nullptr,testButton=nullptr,drawButton=nullptr,identifyControl=nullptr;
    HWND patternButtons[4]{};
    HWND zoneToggle=nullptr,ringToggle=nullptr;
    std::shared_ptr<const ReferenceImage> image; // Style 3: picture chosen by the user.
    ScreenMarkers markers;
    ScreenMarkers::Ring predicted; // Color each LED would emit, physical order.
    RECT monitorRect{};
    LayoutOutput testOutput;
    bool testing=false,drawing=false,dragging=false,draggingLed=false;
    HWND jumpLed=nullptr;
    POINT dragStart{};
    int referenceStyle=0,cachedStyle=-1;
    std::vector<uint32_t> referencePixels;
    static LRESULT CALLBACK backgroundProc(HWND,UINT,WPARAM,LPARAM);
    void paintReference(HDC dc,RECT rect){
        if(referenceStyle==3&&image){
            BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image->width;info.bmiHeader.biHeight=-image->height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
            SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
            StretchDIBits(dc,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,0,0,image->width,image->height,image->pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);return;
        }
        if(cachedStyle!=referenceStyle){referencePixels.resize(320*180);for(int y=0;y<180;++y)for(int x=0;x<320;++x){auto c=referenceColor((x+.5f)/320,(y+.5f)/180,referenceStyle);referencePixels[y*320+x]=(uint32_t(c.r*255+.5f)<<16)|(uint32_t(c.g*255+.5f)<<8)|uint32_t(c.b*255+.5f);}cachedStyle=referenceStyle;}
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=320;info.bmiHeader.biHeight=-180;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        SetStretchBltMode(dc,COLORONCOLOR);StretchDIBits(dc,rect.left,rect.top,rect.right-rect.left,rect.bottom-rect.top,0,0,320,180,referencePixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
    }
    // Colors the strip would emit for the current background and every color setting.
    void predict(){
        auto preview=config;preview.order="RGB";
        const int style=std::min(referenceStyle,2);
        const auto zones=referenceStyle==3&&image?sampleZones(*image,preview):sampleZones(preview,[style](float u,float v){return referenceColor(u,v,style);});
        const auto bytes=encode(zones,preview);
        predicted.points=physicalPositions(config);predicted.colors.resize(bytes.size()/3);
        for(size_t i=0;i<predicted.colors.size();++i){
            const auto c=estimateLedSrgb({bytes[i*3]/255.f,bytes[i*3+1]/255.f,bytes[i*3+2]/255.f},preview);
            predicted.colors[i]=RGB(int(c.r*255+.5f),int(c.g*255+.5f),int(c.b*255+.5f));
        }
    }
    void updateMarkers(){
        if(!zoneToggle)return;
        if(SendMessageW(zoneToggle,BM_GETCHECK,0,0)==BST_CHECKED){
            if(!markers.showZone(monitorRect,physicalZones(config)[size_t(selected)],selected+1)){SendMessageW(zoneToggle,BM_SETCHECK,BST_UNCHECKED,0);throw std::runtime_error("Afficher la zone sur l'ecran demande Windows 10 version 2004 ou plus recent (exclusion de la capture).");}
        }else markers.hideZone();
        if(SendMessageW(ringToggle,BM_GETCHECK,0,0)==BST_CHECKED){
            if(!markers.ringVisible()&&!markers.showRing(monitorRect,[this]{return predicted;})){SendMessageW(ringToggle,BM_SETCHECK,BST_UNCHECKED,0);throw std::runtime_error("Les pastilles demandent Windows 10 version 2004 ou plus recent (exclusion de la capture).");}
            markers.refreshRing();
        }else markers.hideRing();
    }
    void updateLive(){
        if(color||performance||depth)return;
        predict();
        if(testing)testOutput.update(config,selected,SendMessageW(identifyControl,BM_GETCHECK,0,0)==BST_CHECKED,referenceStyle,image);
        if(background)InvalidateRect(background,nullptr,FALSE);
        updateMarkers();
    }
    void toggleBackground(){
        if(background){DestroyWindow(background);background=nullptr;return;}
        auto monitors=screens();if(size_t(config.monitor)>=monitors.size())throw std::runtime_error("Ecran source indisponible.");
        auto r=monitors[config.monitor].desc.DesktopCoordinates;
        WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=backgroundProc;cls.lpszClassName=L"NullightLayoutBackground";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&cls);
        background=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,cls.lpszClassName,L"Fond de réglage Nullight",WS_POPUP|WS_VISIBLE,r.left,r.top,r.right-r.left,r.bottom-r.top,nullptr,nullptr,cls.hInstance,this);
        if(!background)throw std::runtime_error("Impossible d'afficher le fond de reglage.");
        SetWindowPos(background,window,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);SetForegroundWindow(window);
    }
    void drag(int x,int y){
        if(draggingLed){if(std::abs(x-dragStart.x)+std::abs(y-dragStart.y)<3)return;placePhysicalLed(config,selected,{std::clamp((x-400)/560.f,0.f,1.f),std::clamp((y-105)/340.f,0.f,1.f)});showSelected();return;}
        const int a=std::clamp(x,400,960),b=std::clamp(y,105,445);
        if(a==dragStart.x||b==dragStart.y)return;
        Zone zone{float(std::min(a,int(dragStart.x))-400)/560,float(std::min(b,int(dragStart.y))-105)/340,float(std::max(a,int(dragStart.x))-400)/560,float(std::max(b,int(dragStart.y))-105)/340};
        setPhysicalZone(config,selected,zone);showSelected();
    }
    RECT markerRect(LedPoint point)const{
        LONG x=400+LONG(point.x*560),y=105+LONG(point.y*340);
        if(point.x==0)x-=10;else if(point.x==1)x+=10;if(point.y==0)y-=10;else if(point.y==1)y+=10;
        return {x-10,y-10,x+10,y+10};
    }
    HWND add(const wchar_t* cls,const wchar_t* text,int x,int y,int w,int h,int id=0,DWORD style=0){
        auto control=_wcsicmp(cls,WC_COMBOBOXW)==0?ui::createCombo(window,text,style,x,y,w,h,id):CreateWindowExW(0,cls,text,WS_VISIBLE|WS_CHILD|WS_CLIPSIBLINGS|style,x,y,w,h,window,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(control,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        ui::style(control,id==1?1:0);if(*text&&_wcsicmp(cls,L"BUTTON")==0)ui::helpForLabel(control,text);return control;
    }
    HWND field(const wchar_t* label,float value,int y){
        auto caption=add(L"STATIC",label,20,y+3,220,24);ui::helpForLabel(caption,label);
        auto field=add(L"EDIT",valueText(value).c_str(),245,y,105,25,0,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);ui::helpForLabel(field,label);inputs.push_back(field);return field;
    }
    static float number(HWND input){wchar_t text[128]{};GetWindowTextW(input,text,128);std::wstring s=text;std::replace(s.begin(),s.end(),L',',L'.');size_t end=0;float v=std::stof(s,&end);if(end!=s.size()||!std::isfinite(v))throw std::runtime_error("Nombre invalide.");return v;}
    static int integer(HWND input){const float v=number(input);if(v<0||v>4096||v!=std::floor(v))throw std::runtime_error("Nombre entier entre 0 et 4096 attendu.");return int(v);}
    void showSelected(){
        auto zones=makeZones(config);selected=std::clamp(selected,0,config.count()-1);
        const auto z=zones[zoneIndex(size_t(selected),config)];float values[]{z.left*100,z.top*100,z.right*100,z.bottom*100};
        for(int i=0;i<4;++i)ui::setText(zoneInputs[i],valueText(values[i]).c_str());
        ui::setText(summary,(L"sur "+std::to_wstring(config.count())+L" LED").c_str());if(jumpLed)ui::setText(jumpLed,std::to_wstring(selected+1).c_str());
        updateLive();RECT canvas{380,85,980,465};InvalidateRect(window,&canvas,FALSE);
    }
    void controlsFromConfig(){
        const float values[]{float(config.top),float(config.right),float(config.bottom),float(config.left),config.depth*100,config.verticalDepth*100};
        for(int i=0;i<6;++i)ui::setText(inputs[i],valueText(values[i]).c_str());
        int edge=0,start=0;int counts[]{config.top,config.right,config.bottom,config.left};
        while(edge<3&&config.offset>=start+counts[edge]){start+=counts[edge];++edge;}
        int local=config.offset-start;if(edge>=2)local=counts[edge]-1-local;
        SendMessageW(side,CB_SETCURSEL,edge,0);
        ui::setText(position,valueText(100.f*(local+.5f)/std::max(1,counts[edge])).c_str());
        SendMessageW(direction,CB_SETCURSEL,config.reverse?1:0,0);showSelected();
    }
    void applyGeometry(bool regenerate){
        auto next=config;
        next.top=integer(inputs[0]);next.right=integer(inputs[1]);next.bottom=integer(inputs[2]);next.left=integer(inputs[3]);
        next.depth=number(inputs[4])/100;next.verticalDepth=number(inputs[5])/100;
        if(regenerate||next.top!=config.top||next.right!=config.right||next.bottom!=config.bottom||next.left!=config.left){next.customZones.clear();next.ledPositions.clear();}
        else if(next.depth!=config.depth||next.verticalDepth!=config.verticalDepth){
            auto resized=config;resizeCaptureDepth(resized,next.depth,next.verticalDepth);next.customZones=std::move(resized.customZones);
        }
        next.offset=0;next.validate();
        next.offset=startOffset(next,int(SendMessageW(side,CB_GETCURSEL,0,0)),number(position)/100);
        next.reverse=SendMessageW(direction,CB_GETCURSEL,0,0)==1;next.validate();config=std::move(next);showSelected();
    }
    void init(){
        font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        if(color||performance||depth){
            add(L"STATIC",L"À QUOI SERT CE RÉGLAGE ?",720,20,260,35);
            const wchar_t* introduction=depth
                ? L"Ces pourcentages choisissent la largeur de l'image lue près du bord.\n\n2 % correspond à une bande fine. Augmenter lit plus loin vers le centre.\n\nHaut / bas utilise la hauteur de l'écran ; gauche / droite utilise sa largeur."
                : performance
                ? L"Capture écran : combien de fois l'image est analysée par seconde.\n\nSortie LED : combien de messages sont demandés au ruban par seconde.\n\nPrécision : combien de points sont lus dans chaque zone.\n\nLissage : passage rapide ou progressif d'une couleur à l'autre.\n\nClique un champ pour un exemple."
                : L"Ces réglages ajustent les couleurs du ruban.\n\nSaturation renforce ou réduit les teintes. Les gamma de canal corrigent séparément rouge, vert et bleu. Contraste naturel accentue les écarts clair/sombre. Compensation du blanc réduit le poids des mélanges blancs pour mieux distinguer les teintes.\n\nClique un champ pour un exemple.";
            details=add(L"STATIC",introduction,720,70,260,depth?315:350);ui::setHelpTarget(details);
        }
        if(depth){
            add(L"STATIC",L"Profondeur de capture depuis les bords vers le centre",20,18,660,30);
            field(L"Bords haut et bas (%)",config.depth*100,70);
            field(L"Bords gauche et droite (%)",config.verticalDepth*100,110);
            add(L"STATIC",L"Diminuez ces valeurs si les couleurs sont prises trop loin du bord.\n2 % correspond a environ 22 pixels sur un ecran de 1080 pixels de haut,\net 38 pixels sur 1920 pixels de large.\n\nLe nombre, le depart, le sens et la longueur de chaque zone sont conserves.\nLes zones importees sont ajustees sans regenerer le cadre.",20,155,660,125);
            add(L"BUTTON",L"Bords fins : 2 %",20,290,200,32,20,WS_TABSTOP);
            add(L"BUTTON",L"Bords moyens : 5 %",235,290,200,32,21,WS_TABSTOP);
            add(L"BUTTON",L"Appliquer",20,350,155,35,1,WS_TABSTOP|BS_DEFPUSHBUTTON);
            add(L"BUTTON",L"Annuler",190,350,155,35,2,WS_TABSTOP);return;
        }
        if(performance){
            add(L"STATIC",L"Capture, lissage et performances",20,18,650,30);
            field(L"Capture écran (images/s)",float(config.captureFps),70);
            field(L"Sortie LED (trames/s)",float(config.fps),110);
            field(L"Précision (64/256/1024)",float(config.samples),150);
            field(L"Lissage (ms ; 0 = désactivé)",config.smoothMs,190);
            add(L"STATIC",L"Calcul des couleurs",20,234,220,24);
            averagingChoice[0]=add(L"BUTTON",L"Moyenne lumineuse (pixels clairs favorisés)",245,230,420,25,23,BS_AUTORADIOBUTTON|WS_GROUP|WS_TABSTOP);
            averagingChoice[1]=add(L"BUTTON",L"Moyenne visuelle (ombres préservées)",245,258,420,25,24,BS_AUTORADIOBUTTON|WS_TABSTOP);
            SendMessageW(averagingChoice[config.averaging],BM_SETCHECK,BST_CHECKED,0);
            add(L"BUTTON",L"Réactif en jeu",20,300,205,35,36,WS_TABSTOP);
            add(L"BUTTON",L"Transitions douces",240,300,230,35,37,WS_TABSTOP);
            add(L"STATIC",L"Réactif : suit plus vite les changements (lissage 25 ms).\nDoux : transitions plus lentes et progressives (lissage 90 ms).\nCes boutons demandent 30 captures/s, 60 sorties/s et 256 points par LED.\nLe débit USB peut limiter la fréquence réelle. Les couleurs ne sont pas modifiées.",20,350,660,82);
            add(L"BUTTON",L"Appliquer",20,455,155,35,1,WS_TABSTOP|BS_DEFPUSHBUTTON);
            add(L"BUTTON",L"Annuler",190,455,155,35,2,WS_TABSTOP);return;
        }
        if(color){
            add(L"STATIC",L"Calibration couleur - les valeurs 1 sont neutres",20,18,680,30);
            field(L"Saturation (0 a 3)",config.saturation,70);
            field(L"Gamma rouge (0.1 a 4)",config.channelGamma.r,110);
            field(L"Gamma vert (0.1 a 4)",config.channelGamma.g,150);
            field(L"Gamma bleu (0.1 a 4)",config.channelGamma.b,190);
            field(L"Contraste naturel (%)",config.contrastStrength*100,230);
            add(L"BUTTON",L"Naturel : 40 %",370,230,220,27,22,WS_TABSTOP);
            field(L"Compensation du blanc (%)",config.whiteCompensation*100,270);
            add(L"STATIC",L"FIDÉLITÉ DES COULEURS",20,318,400,26);
            add(L"STATIC",L"Type de LED",20,359,220,24);
            ledChoice=add(WC_COMBOBOXW,L"",245,355,345,200,0,CBS_DROPDOWNLIST|WS_TABSTOP);ui::helpForLabel(ledChoice,L"Type de LED");
            for(const auto* s:{L"Désactivé (ancien rendu)",L"WS2812B / SK6812 standard",L"Ruban au blanc très bleuté",L"Ruban au blanc peu bleuté"})SendMessageW(ledChoice,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
            SendMessageW(ledChoice,CB_SETCURSEL,config.ledProfile,0);
            field(L"Correction des LED (%)",config.ledCorrection*100,395);
            add(L"BUTTON",L"Rendu fidèle recommandé",370,395,220,27,25,WS_TABSTOP);
            field(L"Vibrance (%)",config.vibrance*100,435);
            field(L"Couleur dominante (%)",config.dominance*100,475);
            add(L"STATIC",L"Les LED reçoivent les couleurs converties vers leurs propres teintes : même blanc et mêmes couleurs que l'écran.\nVibrance : ravive les couleurs pâles sans changer leur teinte. Couleur dominante : les pixels colorés comptent plus.\nLes gamma RGB multiplient le gamma global ; 1 est neutre. Les mires LED ne sont jamais modifiées.",20,515,960,70);
            add(L"BUTTON",L"Appliquer",20,600,155,35,1,WS_TABSTOP|BS_DEFPUSHBUTTON);
            add(L"BUTTON",L"Annuler",190,600,155,35,2,WS_TABSTOP);return;
        }
        add(L"STATIC",L"Disposition des LED — toujours vue de face",20,15,920,28);
        add(L"STATIC",L"Glisse un numéro pour déplacer sa LED et sa zone. Quantités à gauche = cadre auto ; positions libres prioritaires.",20,43,960,24);
        field(L"LED en haut",float(config.top),85);field(L"LED à droite",float(config.right),120);
        field(L"LED en bas",float(config.bottom),155);field(L"LED à gauche",float(config.left),190);
        field(L"Profondeur haut/bas (%)",config.depth*100,230);field(L"Profondeur gauche/droite (%)",config.verticalDepth*100,265);
        add(L"STATIC",L"Côté de la première LED",20,309,220,24);
        side=add(WC_COMBOBOXW,L"",245,305,105,160,0,CBS_DROPDOWNLIST|WS_TABSTOP);
        ui::helpForLabel(side,L"Côté de la première LED");
        for(const auto* s:{L"Haut",L"Droite",L"Bas",L"Gauche"})SendMessageW(side,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
        add(L"STATIC",L"Position sur ce côté (%)",20,344,220,24);
        position=add(L"EDIT",L"0",245,340,105,25,0,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
        ui::helpForLabel(position,L"Position sur ce côté (%)");
        add(L"STATIC",L"0 = gauche (haut/bas) ou haut (cotes)",20,372,340,24);
        add(L"STATIC",L"Sens, vu de face",20,409,160,24);
        direction=add(WC_COMBOBOXW,L"",180,405,170,160,0,CBS_DROPDOWNLIST|WS_TABSTOP);
        ui::helpForLabel(direction,L"Sens, vu de face");
        for(const auto* s:{L"Horaire",L"Antihoraire"})SendMessageW(direction,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
        add(L"BUTTON",L"Actualiser le cadre",20,450,160,35,10,WS_TABSTOP);
        add(L"BUTTON",L"Placer LED 1",190,450,160,35,11,WS_TABSTOP);
        add(L"BUTTON",L"Importer le profil Hyperion (86 LED)",20,500,330,35,12,WS_TABSTOP);
        add(L"BUTTON",L"Importer zones...",20,545,160,35,13,WS_TABSTOP);
        add(L"BUTTON",L"Exporter zones...",190,545,160,35,14,WS_TABSTOP);
        add(L"BUTTON",L"Régénérer le cadre",20,590,330,35,15,WS_TABSTOP);
        add(L"STATIC",L"Glisser le numéro = déplacer la LED et sa zone. Rectangle jaune = partie de l'image lue.",380,477,620,42);
        add(L"BUTTON",L"LED précédente",380,525,145,32,30,WS_TABSTOP);
        add(L"BUTTON",L"LED suivante",535,525,145,32,31,WS_TABSTOP);
        const wchar_t* names[]{L"Gauche %",L"Haut %",L"Droite %",L"Bas %"};
        for(int i=0;i<4;++i){add(L"STATIC",names[i],380+i*150,570,140,24);zoneInputs[i]=add(L"EDIT",L"0",380+i*150,600,130,25,0,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);ui::helpForLabel(zoneInputs[i],names[i]);}
        drawButton=add(L"BUTTON",L"Dessiner la zone à la souris",380,642,290,35,32,WS_TABSTOP);
        add(L"BUTTON",L"Utiliser les valeurs saisies",685,642,295,35,16,WS_TABSTOP);
        add(L"BUTTON",L"Afficher / masquer le fond écran",20,642,330,35,33,WS_TABSTOP);
        const wchar_t* backgrounds[]{L"4 couleurs",L"Dégradé",L"Noir → gris",L"Image…"};
        for(int i=0;i<4;++i){patternButtons[i]=add(L"BUTTON",backgrounds[i],380+i*150,696,142,35,i<3?38+i:41,WS_TABSTOP);ui::style(patternButtons[i],i==0?2:0);ui::tooltip(patternButtons[i],i<3?L"Choisit le fond d'exemple dans l'image et en plein écran. Le test utilise ce fond simulé, pas le jeu ni la fenêtre de réglage. Les couleurs changent sans rouvrir le port.":L"Charge ta propre image (capture de jeu, photo, PNG ou JPEG). Chaque pastille prend la couleur que sa LED afficherait avec tous tes réglages, et Tester les LED l'envoie au ruban comme en capture. Pour un résultat exact, utilise une capture d'écran à la résolution de ton écran.");}
        identifyControl=add(L"BUTTON",L"Repérer (LED blanche)",380,741,200,26,34,BS_AUTOCHECKBOX|WS_TABSTOP);SendMessageW(identifyControl,BM_SETCHECK,BST_CHECKED,0);
        ui::tooltip(identifyControl,L"Coché : pendant le test, seule la LED sélectionnée s'allume en blanc pour la retrouver sur le ruban. Décoché : les LED reçoivent les couleurs du fond ou de ton image.");
        zoneToggle=add(L"BUTTON",L"Zone sur l'écran",590,741,180,26,45,BS_AUTOCHECKBOX|WS_TABSTOP);
        ui::tooltip(zoneToggle,L"Encadre directement sur ton écran la partie de l'image que lit la LED sélectionnée, avec son numéro. Le cadre est invisible pour la capture : il ne change pas les LED.");
        ringToggle=add(L"BUTTON",L"Pastilles à l'écran",780,741,200,26,46,BS_AUTOCHECKBOX|WS_TABSTOP);
        ui::tooltip(ringToggle,L"Affiche une pastille par LED le long des bords de ton écran, dans la couleur que la LED émettrait. Combine-la avec « Afficher le fond écran » pour comparer image et LED d'un coup d'œil. Invisible pour la capture.");
        ScreenMarkers::registerClass(GetModuleHandleW(nullptr));
        {auto monitors=screens();if(size_t(config.monitor)<monitors.size())monitorRect=monitors[config.monitor].desc.DesktopCoordinates;else monitorRect={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};}
        testButton=add(L"BUTTON",L"Tester les LED",20,696,330,35,35,WS_TABSTOP);
        ui::tooltip(testButton,L"Ouvre le contrôleur pour tester cette disposition sans enregistrer. Si Repérer est coché, seule la LED sélectionnée est blanche ; sinon les LED reçoivent les couleurs du fond simulé. Intensité plafonnée à 35 %. Arrêter le test envoie le noir.");
        jumpLed=add(L"EDIT",L"1",690,528,62,26,0,ES_NUMBER|WS_BORDER|WS_TABSTOP);ui::tooltip(jumpLed,L"Numéro physique à sélectionner, entre 1 et le total du ruban. Clique Aller pour le retrouver, même si plusieurs numéros se superposent.");
        add(L"BUTTON",L"Aller",760,525,70,32,44,WS_TABSTOP);summary=add(L"STATIC",L"",842,532,138,28);
        details=add(L"EDIT",L"Glisse chaque numéro à sa position réelle, même à l'intérieur de l'écran. Sa zone conserve sa taille et suit le numéro.\r\n\r\nDessiner permet ensuite de lire une autre partie de l'image sans déplacer le numéro. Enregistre pour conserver les deux.",20,747,330,110,0,ES_MULTILINE|ES_READONLY|WS_VSCROLL);ui::setHelpTarget(details);
        testStatus=add(L"STATIC",L"Test arrêté. Clique sur Tester les LED pour allumer le repère.",380,777,600,30);
        add(L"BUTTON",L"Enregistrer la disposition",380,815,350,35,1,WS_TABSTOP|BS_DEFPUSHBUTTON);
        add(L"BUTTON",L"Annuler",750,815,230,35,2,WS_TABSTOP);
        SetTimer(window,1,150,nullptr);
        controlsFromConfig();
    }
    void paint(HDC dc){
        if(color||performance||depth)return;const auto zones=physicalZones(config);const auto points=physicalPositions(config);
        RECT screen{400,105,960,445};paintReference(dc,screen);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
        auto captionFont=CreateFontW(-12,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");auto oldFont=SelectObject(dc,captionFont);
        // Each marker is filled with the color its LED would emit; the frame tells
        // the selection (orange), LED 1 (red) and LED 2 (green).
        auto draw=[&](size_t i){
            RECT r=markerRect(points[i]);
            const COLORREF fill=i<predicted.colors.size()?predicted.colors[i]:RGB(30,90,145);
            auto brush=CreateSolidBrush(fill);FillRect(dc,&r,brush);DeleteObject(brush);
            const COLORREF frame=int(i)==selected?RGB(255,150,30):i==0?RGB(230,40,50):i==1?RGB(40,200,80):RGB(10,12,20);
            auto pen=CreatePen(PS_INSIDEFRAME,int(i)==selected||i<2?3:1,frame);auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
            Rectangle(dc,r.left,r.top,r.right,r.bottom);SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
            const float luminance=(.2126f*GetRValue(fill)+.7152f*GetGValue(fill)+.0722f*GetBValue(fill))/255;
            SetTextColor(dc,luminance>.5f?RGB(0,0,0):RGB(255,255,255));
            if(zones.size()<=150){auto label=std::to_wstring(i+1);DrawTextW(dc,label.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
        };
        SelectObject(dc,font);
        auto z=zones[selected];RECT actual{400+LONG(z.left*560),105+LONG(z.top*340),400+LONG(z.right*560),105+LONG(z.bottom*340)};
        auto pen=CreatePen(PS_SOLID,3,RGB(255,240,120));auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));Rectangle(dc,actual.left,actual.top,actual.right,actual.bottom);SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
        RECT middle{470,240,890,300};auto b=CreateSolidBrush(ui::panel);FillRect(dc,&middle,b);DeleteObject(b);DrawTextW(dc,(L"ÉCRAN VU DE FACE — LED "+std::to_wstring(selected+1)+L"\n"+(drawing?L"Glisse dans l'image pour dessiner sa zone":L"Glisse son numéro à la position voulue")).c_str(),-1,&middle,DT_CENTER|DT_WORDBREAK);
        // Markers remain visible and draggable when placed over the central caption.
        SelectObject(dc,captionFont);for(size_t i=0;i<zones.size();++i)if(int(i)!=selected)draw(i);draw(size_t(selected));SelectObject(dc,oldFont);DeleteObject(captionFont);
    }
    std::wstring chooseFile(bool save){
        wchar_t file[32768]{};OPENFILENAMEW dialog{sizeof(dialog)};dialog.hwndOwner=window;
        dialog.lpstrFile=file;dialog.nMaxFile=32768;dialog.lpstrFilter=L"Zones Nullight (*.zones)\0*.zones\0Tous les fichiers\0*.*\0";dialog.lpstrDefExt=L"zones";
        dialog.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        return (save?GetSaveFileNameW(&dialog):GetOpenFileNameW(&dialog))?file:L"";
    }
    void command(int id){
        if(id==44){int number=integer(jumpLed);if(number<1||number>config.count())throw std::runtime_error("Choisissez un numero entre 1 et le total des LED.");selected=number-1;showSelected();return;}
        if((id>=38&&id<=40)||id==41){
            if(id==41){
                wchar_t file[32768]{};OPENFILENAMEW dialog{sizeof(dialog)};dialog.hwndOwner=window;dialog.lpstrFile=file;dialog.nMaxFile=32768;
                dialog.lpstrFilter=L"Images (*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.jxr)\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff;*.jxr\0Tous les fichiers\0*.*\0";
                dialog.Flags=OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
                if(!GetOpenFileNameW(&dialog))return;
                image=std::make_shared<const ReferenceImage>(loadReferenceImage(file));
                ui::setText(patternButtons[3],(L"Image : "+std::filesystem::path(file).stem().wstring()).c_str());ui::tooltip(patternButtons[3],std::wstring(L"Image chargée : ")+file+L"\nClique pour en choisir une autre.");
            }
            referenceStyle=id==41?3:id-38;for(int i=0;i<4;++i){ui::style(patternButtons[i],i==referenceStyle?2:0);InvalidateRect(patternButtons[i],nullptr,FALSE);}showSelected();return;
        }
        if(id==45||id==46){updateMarkers();return;}
        if(performance&&(id==36||id==37)){ui::setText(inputs[0],L"30");ui::setText(inputs[1],L"60");ui::setText(inputs[2],L"256");ui::setText(inputs[3],id==36?L"25":L"90");return;}
        if(id==30||id==31){selected=(selected+config.count()+(id==30?-1:1))%config.count();showSelected();return;}
        if(id==32){drawing=!drawing;ui::setText(drawButton,drawing?L"Dessin activé : glisse dans l'image":L"Dessiner la zone à la souris");ui::style(drawButton,drawing?2:0);InvalidateRect(drawButton,nullptr,FALSE);showSelected();return;}
        if(id==33){toggleBackground();return;}
        if(id==34){updateLive();return;}
        if(id==35){
            if(testing){testOutput.stop();testing=false;ui::setText(testButton,L"Tester les LED");ui::setText(testStatus,L"Test arrêté. Noir envoyé si le contrôleur était accessible.");}
            else{applyGeometry(false);testOutput.start(config,selected,SendMessageW(identifyControl,BM_GETCHECK,0,0)==BST_CHECKED,referenceStyle,image);testing=true;ui::setText(testButton,L"Arrêter le test et éteindre");}
            return;
        }
        if(id==2){DestroyWindow(window);return;}
        if(id==1){
            if(depth){resizeCaptureDepth(config,number(inputs[0])/100,number(inputs[1])/100);}
            else if(performance){config.captureFps=integer(inputs[0]);config.fps=integer(inputs[1]);config.samples=integer(inputs[2]);config.smoothMs=number(inputs[3]);config.averaging=SendMessageW(averagingChoice[1],BM_GETCHECK,0,0)==BST_CHECKED?1:0;config.validate();}
            else if(color){config.saturation=number(inputs[0]);config.channelGamma={number(inputs[1]),number(inputs[2]),number(inputs[3])};config.contrastStrength=number(inputs[4])/100;config.whiteCompensation=number(inputs[5])/100;
                config.ledProfile=std::max(0,int(SendMessageW(ledChoice,CB_GETCURSEL,0,0)));config.ledCorrection=number(inputs[6])/100;config.vibrance=number(inputs[7])/100;config.dominance=number(inputs[8])/100;config.validate();}
            else applyGeometry(false);
            accepted=true;DestroyWindow(window);return;
        }
        if(id==10){applyGeometry(false);return;}
        if(depth&&(id==20||id==21)){for(auto input:inputs)ui::setText(input,id==20?L"2":L"5");return;}
        if(color&&id==22){ui::setText(inputs[4],L"40");return;}
        if(color&&id==25){ // Colorimetric LED conversion replaces the empirical white reduction and saturation boost.
            SendMessageW(ledChoice,CB_SETCURSEL,1,0);
            const std::pair<int,const wchar_t*> values[]{{0,L"1"},{5,L"0"},{6,L"100"},{7,L"40"},{8,L"30"}};
            for(auto [index,text]:values)ui::setText(inputs[size_t(index)],text);return;
        }
        if(id==11){applyGeometry(false);pick=true;ui::setText(summary,L"Cliquez sur la zone ou se trouve la premiere LED physique.");return;}
        if(id==12){
            auto path=std::filesystem::path(profiles)/L"Hyperion-86.zones";
            auto imported=readZones(path.wstring());if(imported.size()!=86)throw std::runtime_error("Profil Hyperion 86 LED absent ou invalide.");
            config.top=27;config.right=17;config.bottom=25;config.left=17;config.depth=.08f;config.verticalDepth=.05f;config.offset=68;config.reverse=true;
            config.ledPositions.clear();
            config.customZones.assign(86,{});for(size_t i=0;i<86;++i)config.customZones[zoneIndex(i,config)]=imported[i];
            config.validate();selected=0;controlsFromConfig();return;
        }
        if(id==13){auto file=chooseFile(false);if(file.empty())return;auto zones=readZones(file);
            applyGeometry(false);if(zones.size()!=size_t(config.count()))throw std::runtime_error("Le total du cadre doit correspondre au nombre de zones du fichier.");
            config.customZones.assign(zones.size(),{});for(size_t i=0;i<zones.size();++i)config.customZones[zoneIndex(i,config)]=zones[i];showSelected();return;
        }
        if(id==14){applyGeometry(false);auto file=chooseFile(true);if(!file.empty())writeZones(file,physicalZones(config));return;}
        if(id==15){applyGeometry(true);controlsFromConfig();return;}
        if(id==16){Zone z{number(zoneInputs[0])/100,number(zoneInputs[1])/100,number(zoneInputs[2])/100,number(zoneInputs[3])/100};setPhysicalZone(config,selected,z);showSelected();return;}
    }
    void click(int x,int y){
        if(color||performance||depth)return;const auto points=physicalPositions(config);POINT mouse{x,y};int hit=-1;
        for(size_t i=0;i<points.size();++i){auto r=markerRect(points[i]);if(PtInRect(&r,mouse)){hit=int(i);if(hit==selected)break;}}
        if(hit>=0){if(pick){config.offset=int(zoneIndex(size_t(hit),config));selected=0;pick=false;controlsFromConfig();}else{selected=hit;showSelected();dragStart={x,y};draggingLed=true;dragging=true;SetCapture(window);}return;}
        if(drawing&&x>=400&&x<=960&&y>=105&&y<=445){dragStart={x,y};draggingLed=false;dragging=true;SetCapture(window);}
    }
};
LRESULT CALLBACK Editor::backgroundProc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto editor=reinterpret_cast<Editor*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if(message==WM_NCCREATE){editor=static_cast<Editor*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(editor));}
    if(!editor)return DefWindowProcW(window,message,wp,lp);
    if(message==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(message==WM_LBUTTONDOWN){SetForegroundWindow(editor->window);return 0;}
    if(message==WM_ERASEBKGND)return 1;
    if(message==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);RECT r{};GetClientRect(window,&r);editor->paintReference(dc,r);
        auto z=physicalZones(editor->config)[editor->selected];auto pen=CreatePen(PS_SOLID,3,RGB(255,255,255));auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
        Rectangle(dc,LONG(z.left*r.right),LONG(z.top*r.bottom),LONG(z.right*r.right),LONG(z.bottom*r.bottom));SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
        EndPaint(window,&ps);return 0;}
    if(message==WM_DESTROY){editor->background=nullptr;return 0;}
    return DefWindowProcW(window,message,wp,lp);
}
LRESULT CALLBACK editorProc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto editor=reinterpret_cast<Editor*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if(message==WM_NCCREATE){editor=static_cast<Editor*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);editor->window=window;SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(editor));}
    if(!editor)return DefWindowProcW(window,message,wp,lp);
    try{
        if(message==WM_CREATE){ui::darkTitle(window);editor->init();SetTimer(window,2,125,nullptr);return 0;}
        if(message==WM_COMMAND&&HIWORD(wp)==BN_CLICKED){editor->command(LOWORD(wp));return 0;}
        if(message==WM_LBUTTONDOWN){editor->click(int(short(LOWORD(lp))),int(short(HIWORD(lp))));return 0;}
        if(message==WM_MOUSEMOVE&&editor->dragging){editor->drag(int(short(LOWORD(lp))),int(short(HIWORD(lp))));return 0;}
        if(message==WM_LBUTTONUP&&editor->dragging){editor->drag(int(short(LOWORD(lp))),int(short(HIWORD(lp))));editor->dragging=false;ReleaseCapture();return 0;}
        if(message==WM_CAPTURECHANGED){editor->dragging=false;editor->draggingLed=false;return 0;}
        if(message==WM_ACTIVATE||message==WM_SIZE){if(ui::foregroundVisible(window))SetTimer(window,2,125,nullptr);else KillTimer(window,2);}
        if(message==WM_TIMER&&wp==2){if(ui::animate(window)){InvalidateRect(window,nullptr,FALSE);ui::repaintChildren(window);}return 0;}
        if(message==WM_TIMER&&wp==1&&editor->testing){auto status=editor->testOutput.status();wchar_t old[1024]{};GetWindowTextW(editor->testStatus,old,1024);if(status!=old){ui::setText(editor->testStatus,status.c_str());ui::tooltip(editor->testStatus,status);}return 0;}
        if(message==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);ui::bufferedPaint(window,dc,[](HWND h,HDC buffer){auto e=reinterpret_cast<Editor*>(GetWindowLongPtrW(h,GWLP_USERDATA));RECT r{};GetClientRect(h,&r);ui::backgroundPaint(buffer,r.right,r.bottom);ui::card(buffer,{8,8,r.right-8,r.bottom-8});e->paint(buffer);ui::publishSurface(h,buffer,r.right,r.bottom);});EndPaint(window,&ps);return 0;}
        if(message==WM_DESTROY){KillTimer(window,1);KillTimer(window,2);ui::releaseSurface(window);editor->testOutput.stop();editor->markers.hideZone();editor->markers.hideRing();if(editor->background)DestroyWindow(editor->background);editor->done=true;DeleteObject(editor->font);return 0;}
        if(message==WM_ERASEBKGND){RECT r{};GetClientRect(window,&r);auto b=CreateSolidBrush(ui::panel);FillRect(reinterpret_cast<HDC>(wp),&r,b);DeleteObject(b);return 1;}
        if(message==WM_DRAWITEM){ui::drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}
        if(message==WM_CTLCOLORSTATIC||message==WM_CTLCOLOREDIT||message==WM_CTLCOLORLISTBOX||message==WM_CTLCOLORBTN)return ui::color(message,wp,lp);
    }catch(const std::exception& e){MessageBoxW(window,errorText(e).c_str(),L"Reglage invalide",MB_OK|MB_ICONWARNING);}
    return DefWindowProcW(window,message,wp,lp);
}
std::vector<std::wstring>* layoutProbe=nullptr; // Set by editorTextOverflows: measure, then close.
bool run(HWND owner,Config& config,bool color,const std::wstring& profiles,bool performance=false,bool depth=false){
    struct HelpScope{HWND previous=ui::setHelpTarget(nullptr);~HelpScope(){ui::setHelpTarget(previous);}} helpScope;
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=editorProc;cls.lpszClassName=L"NullightEditor";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassW(&cls);
    Editor editor;editor.config=config;editor.owner=owner;editor.color=color;editor.profiles=profiles;editor.performance=performance;editor.depth=depth;
    RECT size{0,0,color||performance||depth?1000:1010,performance?510:color?655:depth?410:870};AdjustWindowRect(&size,WS_CAPTION|WS_SYSMENU,FALSE);
    MONITORINFO monitor{sizeof(monitor)};GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor);
    RECT parent{};GetWindowRect(owner,&parent);int width=size.right-size.left,height=size.bottom-size.top;
    const int x=std::clamp(int((parent.left+parent.right-width)/2),int(monitor.rcWork.left),std::max(int(monitor.rcWork.left),int(monitor.rcWork.right)-width));
    const int y=std::clamp(int((parent.top+parent.bottom-height)/2),int(monitor.rcWork.top),std::max(int(monitor.rcWork.top),int(monitor.rcWork.bottom)-height));
    auto window=CreateWindowExW(WS_EX_DLGMODALFRAME|WS_EX_COMPOSITED,cls.lpszClassName,depth?L"Profondeur de capture":performance?L"Capture et performances":color?L"Calibration des couleurs":L"Disposition des LED",WS_CAPTION|WS_SYSMENU|WS_VISIBLE|WS_CLIPCHILDREN,x,y,width,height,owner,nullptr,cls.hInstance,&editor);
    if(!window)throw std::runtime_error("Impossible d'ouvrir l'editeur.");
    if(layoutProbe){
        wchar_t title[128]{};GetWindowTextW(window,title,128);
        for(const auto& problem:ui::textOverflows(window))layoutProbe->push_back(std::wstring(title)+L" : "+problem);
        DestroyWindow(window);return false;
    }
    EnableWindow(owner,FALSE);MSG msg{};
    while(!editor.done){int result=GetMessageW(&msg,nullptr,0,0);if(result<=0){if(result==0)PostQuitMessage(int(msg.wParam));DestroyWindow(window);break;}if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
    EnableWindow(owner,TRUE);SetForegroundWindow(owner);
    if(editor.accepted)config=std::move(editor.config);return editor.accepted;
}
}
bool editLayout(HWND owner,Config& config,const std::wstring& profiles){return run(owner,config,false,profiles);}
bool editColors(HWND owner,Config& config){return run(owner,config,true,L"");}
bool editPerformance(HWND owner,Config& config){return run(owner,config,false,L"",true);}
bool editDepth(HWND owner,Config& config){return run(owner,config,false,L"",false,true);}
std::vector<std::wstring> editorTextOverflows(HWND owner,const Config& config){
    std::vector<std::wstring> problems;layoutProbe=&problems;
    try{auto c=config;run(owner,c,false,L"");c=config;run(owner,c,true,L"");c=config;run(owner,c,false,L"",true);c=config;run(owner,c,false,L"",false,true);}catch(...){layoutProbe=nullptr;throw;}
    layoutProbe=nullptr;return problems;
}
}
