#include "ui.h"
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cwctype>
#include <map>
#include <memory>
#include <vector>
#include <cmath>

namespace nl::ui { namespace {
struct Resources {
    ULONG_PTR graphics=0;
    HBRUSH panelBrush=CreateSolidBrush(panel),fieldBrush=CreateSolidBrush(field),backBrush=CreateSolidBrush(background);
    struct Surface {
        HDC dc=nullptr;HBITMAP image=nullptr,original=nullptr;int width=0,height=0;
        Surface()=default;Surface(const Surface&)=delete;Surface& operator=(const Surface&)=delete;
        ~Surface(){if(dc){SelectObject(dc,original);DeleteObject(image);DeleteDC(dc);}}
        void prepare(HDC target,int w,int h,uint64_t& allocations){
            if(!dc)dc=CreateCompatibleDC(target);
            if(!image||width!=w||height!=h){if(image){SelectObject(dc,original);DeleteObject(image);}image=CreateCompatibleBitmap(target,w,h);++allocations;auto old=SelectObject(dc,image);if(!original)original=static_cast<HBITMAP>(old);width=w;height=h;}
        }
    };
    uint64_t allocations=0;std::map<HWND,Surface> surfaces,buffers; float phase=0; bool motion=true;ULONGLONG lastAnimation=0;
    HWND help=nullptr,tip=nullptr;
    std::map<HWND,std::unique_ptr<std::wstring>> tips;
    Resources(){Gdiplus::GdiplusStartupInput input;Gdiplus::GdiplusStartup(&graphics,&input,nullptr);}
    ~Resources(){buffers.clear();surfaces.clear();DeleteObject(panelBrush);DeleteObject(fieldBrush);DeleteObject(backBrush);Gdiplus::GdiplusShutdown(graphics);}
};
Resources& resources(){static Resources r;return r;}
Gdiplus::Color color(COLORREF c,BYTE alpha=255){return {alpha,GetRValue(c),GetGValue(c),GetBValue(c)};}
void rounded(Gdiplus::GraphicsPath& path,float x,float y,float w,float h,float radius){
    float d=std::min({radius*2,w,h});
    path.AddArc(x,y,d,d,180,90);path.AddArc(x+w-d,y,d,d,270,90);path.AddArc(x+w-d,y+h-d,d,d,0,90);path.AddArc(x,y+h-d,d,d,90,90);path.CloseFigure();
}
void showHelp(HWND window){auto& r=resources();auto found=r.tips.find(window);if(r.help&&found!=r.tips.end()){
    auto text=*found->second;wchar_t cls[32]{};GetClassNameW(r.help,cls,32);
    if(_wcsicmp(cls,L"EDIT")==0){std::wstring lines;for(wchar_t c:text){if(c==L'\n')lines+=L'\r';lines+=c;}text=std::move(lines);}
    SetWindowTextW(r.help,text.c_str());
}}
bool paintsOwnSurface(HWND window){
    wchar_t cls[32]{};GetClassNameW(window,cls,32);
    if(_wcsicmp(cls,L"Static")==0)return true;
    auto type=GetWindowLongPtrW(window,GWL_STYLE)&BS_TYPEMASK;
    return _wcsicmp(cls,L"Button")==0&&(type==BS_OWNERDRAW||type==BS_AUTOCHECKBOX||type==BS_CHECKBOX||type==BS_AUTORADIOBUTTON||type==BS_RADIOBUTTON);
}
void drawControl(HWND window,HDC dc){
    wchar_t cls[32]{};GetClassNameW(window,cls,32);auto styles=GetWindowLongPtrW(window,GWL_STYLE);auto type=styles&BS_TYPEMASK;
    RECT rect{};GetClientRect(window,&rect);
    if(_wcsicmp(cls,L"Button")==0&&type==BS_OWNERDRAW){
        auto state=SendMessageW(window,BM_GETSTATE,0,0);DRAWITEMSTRUCT item{};item.CtlType=ODT_BUTTON;item.CtlID=GetDlgCtrlID(window);item.hwndItem=window;item.hDC=dc;item.rcItem=rect;
        item.itemState=(!IsWindowEnabled(window)?ODS_DISABLED:0)|(GetFocus()==window?ODS_FOCUS:0)|((state&BST_PUSHED)?ODS_SELECTED:0);drawButton(item);return;
    }
    copyBehind(window,dc);
    if(_wcsicmp(cls,L"Button")==0){
        int y=(rect.bottom-14)/2;bool radio=type==BS_AUTORADIOBUTTON||type==BS_RADIOBUTTON;
        {Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::Pen outline(color(GetFocus()==window?accent:muted));Gdiplus::SolidBrush fill(color(accent));
        if(radio)g.DrawEllipse(&outline,1,y,14,14);else g.DrawRectangle(&outline,1,y,14,14);
        if(SendMessageW(window,BM_GETCHECK,0,0)==BST_CHECKED){if(radio)g.FillEllipse(&fill,4,y+3,8,8);else{Gdiplus::Pen tick(color(accent),2);g.DrawLine(&tick,4,y+7,7,y+10);g.DrawLine(&tick,7,y+10,12,y+4);}}}
        rect.left=23;
    }
    int length=GetWindowTextLengthW(window);std::wstring text(size_t(length)+1,L'\0');GetWindowTextW(window,text.data(),length+1);
    auto old=SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(window,WM_GETFONT,0,0)));SetBkMode(dc,TRANSPARENT);SetTextColor(dc,IsWindowEnabled(window)?ink:muted);
    UINT format=DT_NOPREFIX|DT_WORDBREAK;
    if(_wcsicmp(cls,L"Button")==0)format=DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX;
    else {auto kind=styles&SS_TYPEMASK;if(kind==SS_CENTER)format|=DT_CENTER;else if(kind==SS_RIGHT)format|=DT_RIGHT;else if(kind==SS_LEFTNOWORDWRAP)format=DT_SINGLELINE|DT_NOPREFIX;if(styles&SS_CENTERIMAGE)format=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX;}
    DrawTextW(dc,text.c_str(),length,&rect,format);SelectObject(dc,old);
}
LRESULT CALLBACK controlProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(paintsOwnSurface(window)){
        if(message==WM_ERASEBKGND)return 1;
        if(message==WM_PAINT||message==WM_PRINTCLIENT){PAINTSTRUCT ps{};auto dc=message==WM_PAINT?BeginPaint(window,&ps):reinterpret_cast<HDC>(wp);bufferedPaint(window,dc,drawControl);if(message==WM_PAINT)EndPaint(window,&ps);return 0;}
    }
    if(message==WM_SETFOCUS)showHelp(window);
    if(message==WM_MOUSEMOVE){
        if(!GetPropW(window,L"nlHot")){SetPropW(window,L"nlHot",reinterpret_cast<HANDLE>(1));TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,window,0};TrackMouseEvent(&track);InvalidateRect(window,nullptr,FALSE);showHelp(window);}
    }
    if(message==WM_MOUSELEAVE){RemovePropW(window,L"nlHot");InvalidateRect(window,nullptr,FALSE);}
    if(message==WM_NCDESTROY){
        auto& r=resources();if(r.tip){TOOLINFOW tool{sizeof(tool)};tool.hwnd=GetParent(window);tool.uId=reinterpret_cast<UINT_PTR>(window);SendMessageW(r.tip,TTM_DELTOOLW,0,reinterpret_cast<LPARAM>(&tool));}
        r.tips.erase(window);releaseSurface(window);RemovePropW(window,L"nlHot");RemovePropW(window,L"nlRole");RemovePropW(window,L"nlOnPanel");RemoveWindowSubclass(window,controlProc,1);
    }
    return DefSubclassProc(window,message,wp,lp);
}
}
void initialize(){(void)resources();}
void setText(HWND control,const std::wstring& text){
    if(!control)return;
    const int length=GetWindowTextLengthW(control);
    if(length==int(text.size())){std::wstring current(size_t(length)+1,L'\0');GetWindowTextW(control,current.data(),length+1);current.resize(size_t(length));if(current==text)return;}
    // WM_SETREDRAW TRUE also sets WS_VISIBLE: hidden controls take the plain path.
    if(!(GetWindowLongPtrW(control,GWL_STYLE)&WS_VISIBLE)){SetWindowTextW(control,text.c_str());return;}
    SendMessageW(control,WM_SETREDRAW,FALSE,0);SetWindowTextW(control,text.c_str());SendMessageW(control,WM_SETREDRAW,TRUE,0);
    InvalidateRect(control,nullptr,FALSE);
}
std::vector<std::wstring> textOverflows(HWND parent){
    struct Context{std::vector<std::wstring> problems;HWND parent;} context{{},parent};
    EnumChildWindows(parent,[](HWND child,LPARAM lp)->BOOL{
        auto& c=*reinterpret_cast<Context*>(lp);
        if(GetParent(child)!=c.parent||!(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)||GetPropW(child,L"nlCompact"))return TRUE;
        wchar_t cls[64]{};GetClassNameW(child,cls,64);
        const bool isStatic=_wcsicmp(cls,L"Static")==0,isButton=_wcsicmp(cls,L"Button")==0;if(!isStatic&&!isButton)return TRUE;
        const int length=GetWindowTextLengthW(child);if(length==0)return TRUE;
        std::wstring text(size_t(length)+1,L'\0');GetWindowTextW(child,text.data(),length+1);text.resize(size_t(length));
        RECT client{};GetClientRect(child,&client);
        const auto styles=GetWindowLongPtrW(child,GWL_STYLE);const auto type=styles&BS_TYPEMASK;
        const bool box=isButton&&(type==BS_AUTOCHECKBOX||type==BS_CHECKBOX||type==BS_AUTORADIOBUTTON||type==BS_RADIOBUTTON);
        int available=client.right,format=DT_CALCRECT|DT_NOPREFIX;
        if(isButton){format|=DT_SINGLELINE;available-=box?23:24;}else format|=DT_WORDBREAK;
        auto dc=GetDC(child);auto old=SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(child,WM_GETFONT,0,0)));
        RECT need{0,0,std::max(1,available),0};DrawTextW(dc,text.c_str(),length,&need,UINT(format));SelectObject(dc,old);ReleaseDC(child,dc);
        if(need.right>available||need.bottom>client.bottom){
            auto excerpt=text.substr(0,40);for(auto& ch:excerpt)if(ch==L'\n'||ch==L'\r')ch=L' ';
            c.problems.push_back(L"#"+std::to_wstring(GetDlgCtrlID(child))+L" \""+excerpt+L"\" needs "+std::to_wstring(need.right)+L"x"+std::to_wstring(need.bottom)+L", has "+std::to_wstring(available)+L"x"+std::to_wstring(client.bottom));
        }
        return TRUE;
    },reinterpret_cast<LPARAM>(&context));
    return context.problems;
}
HWND setHelpTarget(HWND window){auto previous=resources().help;resources().help=window;return previous;}
void darkTitle(HWND window){BOOL on=TRUE;DwmSetWindowAttribute(window,20,&on,sizeof(on));COLORREF c=background;DwmSetWindowAttribute(window,35,&c,sizeof(c));c=0xFFFFFFFE;DwmSetWindowAttribute(window,34,&c,sizeof(c));}
void setBackdrop(HWND control,bool onPanel){SetPropW(control,L"nlOnPanel",reinterpret_cast<HANDLE>(INT_PTR(onPanel?1:2)));}
void style(HWND control,int role){
    wchar_t cls[64]{};GetClassNameW(control,cls,64);
    SetPropW(control,L"nlRole",reinterpret_cast<HANDLE>(INT_PTR(role)));
    if(_wcsicmp(cls,L"Button")==0){
        auto type=GetWindowLongPtrW(control,GWL_STYLE)&BS_TYPEMASK;
        if(type==BS_PUSHBUTTON||type==BS_DEFPUSHBUTTON)SetWindowLongPtrW(control,GWL_STYLE,(GetWindowLongPtrW(control,GWL_STYLE)&~BS_TYPEMASK)|BS_OWNERDRAW);
    }
    if(_wcsicmp(cls,L"Edit")==0||_wcsicmp(cls,L"ComboBox")==0||_wcsicmp(cls,L"Button")==0)SetWindowTheme(control,L"DarkMode_Explorer",nullptr);
    SetWindowSubclass(control,controlProc,1,0);
}
void tooltip(HWND control,const std::wstring& text){
    if(text.empty())return;auto& r=resources();
    if(!r.tip){
        r.tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,GetAncestor(control,GA_ROOT),nullptr,GetModuleHandleW(nullptr),nullptr);
        SetWindowTheme(r.tip,L"",L"");SendMessageW(r.tip,TTM_SETTIPBKCOLOR,panel,0);SendMessageW(r.tip,TTM_SETTIPTEXTCOLOR,ink,0);
        SendMessageW(r.tip,WM_SETFONT,SendMessageW(control,WM_GETFONT,0,0),FALSE);
        SendMessageW(r.tip,TTM_SETMAXTIPWIDTH,0,450);SendMessageW(r.tip,TTM_SETDELAYTIME,TTDT_INITIAL,400);SendMessageW(r.tip,TTM_SETDELAYTIME,TTDT_AUTOPOP,18000);
    }
    bool exists=r.tips.contains(control);r.tips[control]=std::make_unique<std::wstring>(text);
    TOOLINFOW tool{sizeof(tool)};tool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tool.hwnd=GetParent(control);tool.uId=reinterpret_cast<UINT_PTR>(control);tool.lpszText=r.tips[control]->data();
    SendMessageW(r.tip,exists?TTM_UPDATETIPTEXTW:TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&tool));
}
std::wstring explanation(const std::wstring& input){
    std::wstring label=input;for(auto& c:label)c=wchar_t(std::towlower(c));
    auto has=[&](const wchar_t* word){return label.find(word)!=std::wstring::npos;};
    if(has(L"type de led"))return input+L"\n\nLes LED n'ont pas les mêmes couleurs de base que l'écran : leur blanc est bleuté et leur vert plus pur. Nullight convertit chaque couleur pour que le ruban émette la même teinte que l'écran.\n\nStandard convient à la plupart des WS2812B / SK6812. Si le blanc reste bleuté, essaie « blanc très bleuté » ; s'il devient jaune, « blanc peu bleuté ». Désactivé : ancien rendu.";
    if(has(L"correction des led"))return input+L"\n\nForce de la conversion vers les couleurs des LED.\n\n100 % : teintes fidèles à l'écran, blanc neutre (D65). 0 % : aucune conversion.\n\nAvec la conversion, la compensation du blanc peut souvent rester entre 0 et 25 %.";
    if(has(L"vibrance"))return input+L"\n\nRend plus colorées les couleurs pâles (ciel, coucher de soleil, brume) sans toucher aux couleurs déjà vives ni aux gris. La teinte est conservée, contrairement à la saturation.\n\nExemple : 40 % fait passer un ciel pêche presque blanc à un orange net. 0 désactive.";
    if(has(L"couleur dominante"))return input+L"\n\nDans chaque zone, les pixels colorés comptent davantage que les gris et les noirs. Un néon violet au bord d'une route grise reste violet au lieu de devenir gris-mauve.\n\n0 % : moyenne simple. 30 % : équilibré. 100 % : très marqué.";
    if(has(L"compensation du blanc"))return input+L"\n\nRéduit la contribution des mélanges blancs et des couleurs secondaires après le gamma, sans baisser les couleurs primaires pures.\n\n0 % conserve l’ancien rendu. 100 % réduit un blanc pur à environ un tiers, et un jaune pur à la moitié, avant la luminosité globale.\n\nLe blanc reste neutre mais moins lumineux. Ce réglage peut mieux faire ressortir les teintes ; il ne crée pas de détails absents de la capture. Les mires ne sont pas modifiées.";
    if(has(L"gamma"))return input+L"\n\n"+L"Change surtout la clarté des tons moyens du ruban. Plus la valeur est grande, plus ces tons sont sombres.\n\nExemple : 2,2 assombrit davantage que 1,8.\n\nGamma rouge / vert / bleu multiplie le gamma global : 1 n'ajoute aucune correction. Plage : 0,1 à 4.";
    if(has(L"contraste"))return input+L"\n\n"+L"Accentue l'écart entre les zones claires et sombres, sans éclaircir toute la scène.\n\nExemple : 0 désactive l'effet ; 40 donne un effet modéré.\n\nPour comparer les couleurs sans cet effet, mets temporairement 0. Les mires de test ne sont pas modifiées.";
    if(has(L"saturation"))return input+L"\n\n"+L"Règle la force des teintes.\n\nExemple : 1 conserve les couleurs ; 0 les rend grises ; 1,2 les accentue légèrement.\n\nUne valeur trop forte rend les couleurs artificielles. Plage : 0 à 3.";
    if(has(L"gain rouge")||has(L"gain vert")||has(L"gain bleu"))return input+L"\n\n"+L"Règle la quantité de ce canal dans la lumière du ruban. 1 est neutre.\n\nExemple : si le blanc paraît trop rouge, baisser le gain rouge peut l'équilibrer.\n\nSi les mires affichent des couleurs inversées, corrige plutôt l'ordre RGB. Plage : 0 à 3.";
    if(has(L"luminosit"))return input+L"\n\n"+L"Règle la puissance globale de la lumière.\n\nExemple : 60 % envoie moins de lumière que 100 %, en gardant les réglages de couleur.\n\nSi les tons sont délavés, le gamma peut aussi être en cause. Plage : 0 à 100 %.";
    if(has(L"seuil noir"))return input+L"\n\n"+L"Coupe les très faibles valeurs pour éviter que le ruban reste légèrement allumé sur une image noire.\n\nExemple : augmenter le seuil éteint davantage de nuances sombres.\n\nTrop élevé, il efface les détails de nuit. Plage : 0 à 10 % de lumière linéaire.";
    if(has(L"profondeur")||has(L"bords haut")||has(L"bords gauche"))return input+L"\n\n"+L"Largeur de la bande de l'image analysée près du bord.\n\nExemple : 2 % en haut / bas représente environ 22 pixels sur un écran de 1080 pixels de haut.\n\nDiminue si les LED prennent des couleurs trop loin du bord. Augmenter lit davantage vers le centre. Plage : 0,5 à 50 %.";
    if(has(L"position sur")||has(L"premiere led")||has(L"première led")||has(L"décalage")||has(L"decalage"))return input+L"\n\n"+L"Indique le départ du ruban, avec l'écran vu de face.\n\nExemple : Bas, près de 0 %, place le départ vers le coin inférieur gauche.\n\nSur haut / bas, 0 % est à gauche ; sur les côtés, 0 % est en haut. Le sens règle ensuite où va la deuxième LED.";
    if(has(L"sens"))return input+L"\n\n"+L"Direction du ruban après la première LED, avec l'écran vu de face.\n\nExemple : en partant du bas-gauche vers la droite, le sens est antihoraire.\n\nLa mire LED 1 rouge / LED 2 verte permet de vérifier ce sens. Les flèches de l'aperçu ne représentent pas le câble.";
    if(has(L"led en")||has(L"led à")||has(L"led a"))return input+L"\n\n"+L"Nombre de LED utilisé pour construire ce côté du cadre automatique.\n\nExemple : 27 en haut répartit 27 LED sur ce bord. Les placements libres restent prioritaires tant que les quantités ne changent pas.\n\nChanger une quantité recrée le cadre et retire les placements libres. Total : 1 à 4096 LED.";
    if(has(L"gauche %")||has(L"droite %")||has(L"haut %")||has(L"bas %"))return input+L"\n\n"+L"Limite du rectangle de l'image lu par la LED choisie. L'origine est en haut à gauche.\n\nExemple : Gauche 0, Droite 10, Haut 90, Bas 100 choisit le coin inférieur gauche.\n\nLe rectangle peut aussi être dessiné à la souris. Cela ne déplace pas le numéro de la LED.";
    if(has(L"marge"))return input+L"\n\n"+L"Ignore une bande identique sur les deux bords de cet axe, avec le cadre automatique.\n\nExemple : 5 % gauche / droite ignore 5 % de chaque côté.\n\nGrisé avec tes zones personnalisées : règle alors leurs rectangles dans Disposition. Plage : 0 à 40 %.";
    if(has(L"hdr"))return input+L"\n\n"+L"À laisser tel quel si le HDR est désactivé dans Windows : ce réglage n'agit pas sur une capture classique sans HDR.\n\nEn HDR, il règle la conversion du blanc de référence.\n\nExemple : 203 est la valeur de départ. Plage : 80 à 1000 nits. Le rendu HDR reste expérimental.";
    if(has(L"précision")||has(L"precision"))return input+L"\n\n"+L"Nombre de points lus dans le rectangle de chaque LED pour calculer sa couleur moyenne.\n\n64 : moins de travail GPU. 256 : compromis. 1024 : analyse plus fine, plus coûteuse.\n\nCela ne change ni le nombre de LED ni la cadence. Seules ces trois valeurs sont acceptées.";
    if(has(L"lissage"))return input+L"\n\n"+L"Rend les changements de couleur plus ou moins progressifs.\n\nExemple : 0 = direct ; 25 ms = rapide ; 90 ms = plus doux, mais plus lent à réagir.\n\nCette durée n'est pas un retard fixe : approcher toute la nouvelle couleur prend environ trois fois la valeur. Plage : 0 à 1000 ms.";
    if(has(L"sortie led")||has(L"cadence led"))return input+L"\n\n"+L"Nombre de messages par seconde demandés au contrôleur LED.\n\nExemple : 60 demande 60 envois/s. En USB, le débit et le nombre de LED peuvent imposer une cadence plus faible.\n\nCe n'est pas le nombre de captures ni les FPS du jeu. Plage : 1 à 144.";
    if(has(L"capture écran (images")||has(L"capture ecran (images"))return input+L"\n\n"+L"Combien de fois l'écran est analysé par seconde.\n\nExemple : 30 demande une lecture environ toutes les 33 ms. Augmenter suit mieux les changements, mais augmente le travail de capture.\n\nCe ne sont pas les FPS du jeu. Une image fixe peut ne produire aucune nouvelle image. Plage : 1 à 144.";
    if(has(L"moyenne")||has(L"calcul des couleurs"))return input+L"\n\n"+L"Choisit comment résumer les pixels d'une même zone.\n\nMoyenne visuelle : garde davantage les ombres d'une zone mêlant clair et sombre.\nMoyenne lumineuse : donne plus de poids aux pixels clairs.\n\nUne zone uniforme reste identique. Compare sur la même scène, avec le contraste à 0.";
    if(has(L"débit")||has(L"debit"))return input+L"\n\n"+L"Vitesse de la liaison USB. Elle doit être exactement celle prévue par le firmware du contrôleur.\n\nExemple : ta configuration utilise 115200 bauds.\n\nChoisir un nombre plus grand sans adapter le firmware peut empêcher les LED de fonctionner. Ce réglage ne modifie pas le firmware.";
    if(has(L"port usb"))return input+L"\n\n"+L"Port COM auquel ton contrôleur est connecté.\n\nExemple : COM4 dans ta configuration. Actualiser relit les ports disponibles.\n\nUn seul logiciel peut utiliser ce port à la fois : ferme l'ancienne version et Hyperion avant de démarrer.";
    if(has(L"ipv4"))return input+L"\n\n"+L"Adresse du récepteur réseau compatible DDP, par exemple WLED.\n\nExemple : 192.168.1.50 désigne un appareil sur le réseau local.\n\nCe champ n'est utilisé qu'avec la connexion WLED / DDP. Il n'a aucun effet sur ton branchement USB.";
    if(has(L"ordre"))return input+L"\n\n"+L"Ordre dans lequel le contrôleur attend le rouge, le vert et le bleu.\n\nExemple : choisis l'ordre qui donne bien du rouge sur la mire rouge, du vert sur la verte et du bleu sur la bleue. RGB fonctionne dans ta configuration.\n\nCela ne règle pas la position du ruban.";
    if(has(L"connexion")||has(L"contrôleur")||has(L"controleur"))return input+L"\n\n"+L"Choisit comment envoyer les couleurs.\n\nSimulation : aucun envoi physique.\nUSB / Adalight : contrôleur branché en USB.\nWLED / DDP : récepteur compatible sur le réseau.\n\nPour ton ruban actuel, utilise USB / Adalight avec le bon port et débit.";
    if(has(L"écran source")||has(L"ecran source"))return input+L"\n\n"+L"Moniteur dont le contenu visible est analysé. Sa résolution est détectée automatiquement.\n\nExemple : avec deux écrans, choisis celui sur lequel tu joues.\n\nLes fenêtres devant le jeu font partie de la capture. Réduis Nullight pour comparer les couleurs du jeu.";
    if(has(L"mode"))return input+L"\n\n"+L"Choisit l'Ambilight ou un test.\n\nCapture écran : suit l'image affichée. Les mires vérifient les couleurs ; LED mobile et LED 1 / LED 2 vérifient le parcours du ruban.\n\nLes repères physiques servent à retrouver les numéros, indépendamment du décalage des zones.";
    if(has(L"fond écran"))return input+L"\n\n"+L"Affiche l'image d'exemple derrière l'éditeur sur le moniteur source. Reclique pour la masquer.\n\nLe contour blanc montre la zone de la LED choisie.\n\nLe test des LED utilise ce fond simulé, pas le jeu ni les fenêtres visibles.";
    if(has(L"dessiner")||has(L"dessin"))return input+L"\n\n"+L"Active le dessin du rectangle lu par la LED choisie. Clique puis glisse en diagonale dans l'image.\n\nLe rectangle jaune et les quatre limites se mettent à jour. Le numéro ne se déplace pas.\n\nPour déplacer le numéro et sa zone ensemble, glisse directement le numéro.";
    if(has(L"repérer"))return input+L"\n\n"+L"Coché : seule la LED choisie s'allume en blanc pour la retrouver sur le ruban.\n\nDécoché : toutes les LED affichent les couleurs du fond d'exemple selon leurs zones.\n\nClique Tester les LED pour commencer. La luminosité de ce test est plafonnée à 35 %.";
    if(has(L"led précédente")||has(L"led suivante")||has(L"aller"))return input+L"\n\n"+L"Sélectionne une LED par son numéro dans le câble.\n\nPrécédente / suivante change d'un numéro. Aller utilise le numéro saisi, pratique si des marqueurs se superposent.\n\nAvec Repérer et le test actifs, le repère blanc suit la sélection.";
    if(has(L"valeurs saisies")||has(L"modifier cette zone"))return input+L"\n\n"+L"Applique les quatre limites du rectangle à la seule LED choisie.\n\nExemple : modifier Haut rapproche ou éloigne le bord supérieur de sa zone.\n\nLe numéro reste à sa place. Enregistre ensuite la disposition pour conserver le changement.";
    if(has(L"réactif en jeu"))return input+L"\n\n"+L"Remplit les champs avec 30 captures/s, 60 sorties/s, 256 points par LED et un lissage de 25 ms.\n\nCe préréglage suit rapidement les changements. Le plafond USB reste appliqué.\n\nLes couleurs et la disposition ne changent pas. Appliquer valide ces valeurs.";
    if(has(L"transitions douces"))return input+L"\n\n"+L"Remplit les champs avec 30 captures/s, 60 sorties/s, 256 points et un lissage de 90 ms.\n\nLes changements sont plus progressifs, mais plus lents à atteindre leur nouvelle couleur.\n\nLes couleurs et la disposition ne changent pas. Appliquer valide ces valeurs.";
    if(has(L"annuler"))return input+L"\n\n"+L"Ferme l'éditeur sans enregistrer ses changements. Un test LED actif est arrêté.\n\nLa capture reste arrêtée ; clique Appliquer et démarrer dans la fenêtre principale pour la reprendre.";
    if(has(L"appliquer")||has(L"enregistrer"))return input+L"\n\n"+L"Valide et enregistre les changements de cet éditeur.\n\nCela ne relance pas automatiquement l'Ambilight. Clique ensuite Appliquer et démarrer dans la fenêtre principale.";
    if(has(L"régénérer")||has(L"regenerer"))return input+L"\n\n"+L"Recrée un cadre automatique avec les quantités et profondeurs saisies.\n\nLes positions libres et les rectangles individuels sont remplacés dans l'éditeur.\n\nAnnuler permet d'abandonner cette remise à zéro avant l'enregistrement.";
    if(has(L"placer led 1"))return input+L"\n\n"+L"Active le choix du départ au clic. Clique ensuite le numéro situé au début réel du ruban.\n\nLe sens se règle séparément. Utilise les repères LED 1 rouge et LED 2 verte pour le vérifier.";
    if(has(L"actualiser le cadre"))return input+L"\n\n"+L"Met à jour le schéma avec les valeurs saisies.\n\nChanger une quantité recrée le cadre. Changer seulement une profondeur adapte les rectangles.\n\nEnregistrer conserve le résultat ; Annuler abandonne ces modifications.";
    if(has(L"importer le profil"))return input+L"\n\n"+L"Charge le profil fourni de 86 LED : 27 en haut, 17 à droite, 25 en bas et 17 à gauche.\n\nIl remplace aussi le départ, les profondeurs et les placements libres dans l'éditeur.\n\nEnregistrer valide ; Annuler conserve tes anciens réglages.";
    if(has(L"importer zones"))return input+L"\n\n"+L"Charge les rectangles de capture depuis un fichier .zones. Le nombre de lignes doit correspondre au total du ruban.\n\nCe fichier contient les zones dans l'ordre physique, pas les paramètres de connexion ni la calibration des couleurs.";
    if(has(L"exporter zones"))return input+L"\n\n"+L"Enregistre les rectangles actuels dans un fichier .zones, dans l'ordre physique du ruban.\n\nCela permet de les réimporter. Les positions libres des numéros, la connexion et les réglages de couleur ne sont pas inclus dans ce fichier.";
    return input+L"\n\nClique dans le champ du paramètre pour afficher son rôle et un exemple. Les changements sont conservés lorsque tu les appliques.";
}
void helpForLabel(HWND control,const std::wstring& label){tooltip(control,explanation(label));}
LRESULT color(UINT message,WPARAM wp,LPARAM lp){
    auto dc=reinterpret_cast<HDC>(wp);auto window=reinterpret_cast<HWND>(lp);auto& r=resources();
    SetTextColor(dc,IsWindowEnabled(window)?ink:muted);
    wchar_t cls[64]{};GetClassNameW(window,cls,64);
    const bool edit=message==WM_CTLCOLOREDIT||message==WM_CTLCOLORLISTBOX||_wcsicmp(cls,L"Edit")==0;
    if(edit){SetBkColor(dc,field);SetBkMode(dc,OPAQUE);return reinterpret_cast<LRESULT>(r.fieldBrush);}
    copyBehind(window,dc);SetBkMode(dc,TRANSPARENT);return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
}
void drawButton(const DRAWITEMSTRUCT& item){
    auto& r=resources();(void)r;int role=int(reinterpret_cast<INT_PTR>(GetPropW(item.hwndItem,L"nlRole")));
    bool hot=GetPropW(item.hwndItem,L"nlHot")!=nullptr,pressed=(item.itemState&ODS_SELECTED)!=0,disabled=(item.itemState&ODS_DISABLED)!=0;
    COLORREF fill=role==1?accent:role==2?RGB(20,44,59):role==3?RGB(58,26,44):role==4?background:RGB(24,35,55);
    COLORREF foreground=role==1?RGB(4,20,30):role==2?accent:role==3?RGB(255,156,174):ink;
    if(disabled)foreground=muted;if(pressed)fill=RGB(37,69,87);else if(hot&&role!=1)fill=RGB(36,52,77);
    copyBehind(item.hwndItem,item.hDC);
    auto rect=item.rcItem;
    {Gdiplus::Graphics g(item.hDC);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath path;rounded(path,float(rect.left)+.5f,float(rect.top)+.5f,float(rect.right-rect.left)-1,float(rect.bottom-rect.top)-1,9);
    Gdiplus::SolidBrush brush(color(fill,role==4&&!hot?0:role==1?255:185));Gdiplus::Pen pen(color((item.itemState&ODS_FOCUS)||role==2?accent:edge));g.FillPath(&brush,&path);if(role!=4)g.DrawPath(&pen,&path);}
    wchar_t text[512]{};GetWindowTextW(item.hwndItem,text,512);if(GetPropW(item.hwndItem,L"nlCompact")){const wchar_t* icons[]{L"⌂",L"◈",L"◐",L"▣",L"◉",L"?"};int i=GetDlgCtrlID(item.hwndItem)-200;if(i>=0&&i<6)wcscpy_s(text,icons[i]);}SetBkMode(item.hDC,TRANSPARENT);SetTextColor(item.hDC,foreground);
    auto font=reinterpret_cast<HFONT>(SendMessageW(item.hwndItem,WM_GETFONT,0,0));auto old=SelectObject(item.hDC,font);InflateRect(&rect,-12,-2);
    DrawTextW(item.hDC,text,-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);SelectObject(item.hDC,old);
}
void bufferedPaint(HWND window,HDC target,void(*draw)(HWND,HDC)){
    RECT rect{};GetClientRect(window,&rect);if(!target||rect.right<=0||rect.bottom<=0)return;
    auto& buffer=resources().buffers[window];buffer.prepare(target,rect.right,rect.bottom,resources().allocations);
    // Keep every frame self-contained, even when a callback uses a viewport/font.
    int saved=SaveDC(buffer.dc);draw(window,buffer.dc);RestoreDC(buffer.dc,saved);
    BitBlt(target,0,0,rect.right,rect.bottom,buffer.dc,0,0,SRCCOPY);
}
void publishSurface(HWND window,HDC dc,int width,int height){
    auto& s=resources().surfaces[window];s.prepare(dc,width,height,resources().allocations);BitBlt(s.dc,0,0,width,height,dc,0,0,SRCCOPY);
}
uint64_t bufferAllocations(){return resources().allocations;}
void releaseSurface(HWND window){resources().surfaces.erase(window);resources().buffers.erase(window);}
void copySurface(HWND window,HDC dc,int width,int height){auto it=resources().surfaces.find(window);if(it!=resources().surfaces.end())BitBlt(dc,0,0,width,height,it->second.dc,0,0,SRCCOPY);}
void copyBehind(HWND window,HDC dc){
    auto it=resources().surfaces.find(GetParent(window));RECT r{};GetClientRect(window,&r);
    if(it==resources().surfaces.end()){FillRect(dc,&r,resources().backBrush);return;}
    POINT origin{};MapWindowPoints(window,GetParent(window),&origin,1);BitBlt(dc,0,0,r.right,r.bottom,it->second.dc,origin.x,origin.y,SRCCOPY);
}
void repaintChildren(HWND window){EnumChildWindows(window,[](HWND child,LPARAM)->BOOL{wchar_t cls[64]{};GetClassNameW(child,cls,64);if(IsWindowVisible(child)&&_wcsicmp(cls,L"Edit")!=0)InvalidateRect(child,nullptr,FALSE);return TRUE;},0);}
void setMotionEnabled(bool enabled){resources().motion=enabled;resources().lastAnimation=0;}
bool motionEnabled(){return resources().motion;}
bool foregroundVisible(HWND window){return IsWindowVisible(window)&&!IsIconic(window)&&GetForegroundWindow()==window;}
bool animate(HWND window){auto& r=resources();if(!r.motion||!foregroundVisible(window)){r.lastAnimation=0;return false;}auto now=GetTickCount64();float elapsed=r.lastAnimation?float(std::min<ULONGLONG>(now-r.lastAnimation,250)):125.f;r.lastAnimation=now;r.phase+=elapsed*.00066f;return true;}
void backgroundPaint(HDC dc,int width,int height,float phase){
    if(phase<0)phase=resources().phase;
    // Small procedural image: bounded CPU cost, no full-window blur or readback.
    std::array<unsigned long,240*160> pixels{};float centers[4][2];
    for(int i=0;i<4;++i){centers[i][0]=120+95*std::sin(phase*.4f+i*1.8f);centers[i][1]=80+65*std::cos(phase*.3f+i*2.f);}
    for(int y=0;y<160;++y)for(int x=0;x<240;++x){float r=5,g=8,b=16;
        for(int i=0;i<4;++i){float dx=(x-centers[i][0])/125,dy=(y-centers[i][1])/95;float intensity=std::max(0.f,1-dx*dx-dy*dy);intensity=intensity*intensity*.5f;r+=intensity*(i%2?90:5);g+=intensity*(i%2?30:85);b+=intensity*(i%2?130:100);}
        pixels[y*240+x]=(static_cast<unsigned long>(std::min(255.f,r))<<16)|(static_cast<unsigned long>(std::min(255.f,g))<<8)|static_cast<unsigned long>(std::min(255.f,b));
    }
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=240;info.bmiHeader.biHeight=-160;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    auto oldMode=SetStretchBltMode(dc,HALFTONE);POINT origin{};SetBrushOrgEx(dc,0,0,&origin);StretchDIBits(dc,0,0,width,height,0,0,240,160,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);SetBrushOrgEx(dc,origin.x,origin.y,nullptr);SetStretchBltMode(dc,oldMode);
    Gdiplus::Graphics g(dc);
    for(int i=0;i<65;++i){Gdiplus::SolidBrush stars(Gdiplus::Color(BYTE(35+30*(1+std::sin(phase+i))),170,195,235));int x=(i*193+37)%std::max(1,width),y=(i*127+29)%std::max(1,height);g.FillEllipse(&stars,x,y,i%5==0?2:1,i%5==0?2:1);}
}
void card(HDC dc,RECT rect){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::GraphicsPath path;rounded(path,float(rect.left),float(rect.top),float(rect.right-rect.left),float(rect.bottom-rect.top),14);Gdiplus::SolidBrush b(color(panel,100));Gdiplus::Pen p(color(edge,100));g.FillPath(&b,&path);g.DrawPath(&p,&path);}
void sidebar(HDC dc,RECT rect){Gdiplus::Graphics g(dc);Gdiplus::SolidBrush b(color(background,155));g.FillRectangle(&b,int(rect.left),int(rect.top),int(rect.right-rect.left),int(rect.bottom-rect.top));}
}
