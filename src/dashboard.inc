HWND sidebarBrand=nullptr,sidebarSubtitle=nullptr,sidebarFooter=nullptr;
void layoutSidebar(bool open){
    if(open==sidebarOpen)return;sidebarOpen=open;
    for(auto& [child,logical]:contentControls){auto r=contentRect(logical);MoveWindow(child,r.left,r.top,r.right-r.left,r.bottom-r.top,FALSE);}
    nl::ui::setText(sidebarBrand,open?L"Nullight":L"N");MoveWindow(sidebarBrand,open?25:24,31,open?164:44,44,TRUE);
    ShowWindow(sidebarSubtitle,open?SW_SHOW:SW_HIDE);ShowWindow(sidebarFooter,open?SW_SHOW:SW_HIDE);
    for(int i=0;i<6;++i){SetPropW(navigation[i],L"nlCompact",reinterpret_cast<HANDLE>(INT_PTR(open?0:1)));MoveWindow(navigation[i],open?16:12,146+i*54,open?175:48,38,TRUE);}
    backdropPage=-1;InvalidateRect(mainWindow,nullptr,FALSE);nl::ui::repaintChildren(mainWindow);
}
void updateSidebar(){
    if(IsIconic(mainWindow))return;
    POINT cursor{};GetCursorPos(&cursor);ScreenToClient(mainWindow,&cursor);RECT client{};GetClientRect(mainWindow,&client);
    bool open=GetForegroundWindow()==mainWindow&&cursor.x>=0&&cursor.y>=0&&cursor.y<client.bottom&&cursor.x<(sidebarOpen?210:72);
    layoutSidebar(open);
}
// Native UI only. Capture and output retain their independent clocks.
void label(const wchar_t* text,int x,int y,int width,int height=26,bool onPanel=true){
    auto h=control(L"STATIC",text,0,x,y,width,height);nl::ui::setBackdrop(h,onPanel);
}
HWND button(const wchar_t* text,int x,int y,int width,int id,int role=0){
    auto h=control(L"BUTTON",text,WS_TABSTOP,x,y,width,38,id);nl::ui::style(h,role);return h;
}
void fieldAt(size_t index,int y,const wchar_t* title=nullptr){
    auto& f=fields[index];const auto caption=title?title:f.label;
    auto l=control(L"STATIC",caption,0,256,y+5,345,26);nl::ui::helpForLabel(l,caption);
    if(index==19){
        f.control=control(WC_COMBOBOXW,L"",CBS_DROPDOWN|CBS_AUTOHSCROLL|WS_TABSTOP,620,y,190,240);
        for(const auto& port:nl::serialPorts())SendMessageW(f.control,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(port.c_str()));
        nl::ui::setText(f.control,setting(f.key,f.initial).c_str());
    }else f.control=control(L"EDIT",setting(f.key,f.initial).c_str(),WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,620,y,190,29);
    nl::ui::helpForLabel(f.control,caption);
}
void refreshSummary(){
    try{
        auto c=readConfig();
        auto value=std::to_wstring(c.count())+L" LED";nl::ui::setText(statLeds,value.c_str());
        value=std::to_wstring(c.captureFps)+L" images/s";nl::ui::setText(statCapture,value.c_str());
        nl::ui::setText(statState,engine.running()?L"En cours":L"À l'arrêt");
        const wchar_t* profiles[]{L"non corrigées",L"standard",L"blanc très bleuté",L"blanc peu bleuté"};
        // Eight short lines: the card shows everything without clipping.
        std::wostringstream s;
        s<<L"Luminosité "<<int(c.brightness*100+.5f)<<L" %  ·  Gamma "<<decimal(c.gamma,1)
         <<L"\nContraste "<<int(c.contrastStrength*100+.5f)<<L" %  ·  Blanc "<<int(c.whiteCompensation*100+.5f)<<L" %"
         <<L"\nVibrance "<<int(c.vibrance*100+.5f)<<L" %  ·  Domin. "<<int(c.dominance*100+.5f)<<L" %"
         <<L"\nLED "<<profiles[std::clamp(c.ledProfile,0,3)]
         <<L"\nGains RVB "<<decimal(c.gain.r,2)<<L" / "<<decimal(c.gain.g,2)<<L" / "<<decimal(c.gain.b,2)
         <<L"\n"<<(c.averaging?L"Moyenne visuelle":L"Moyenne lumineuse")
         <<L"\nBords "<<decimal(c.depth*100,0)<<L" % / "<<decimal(c.verticalDepth*100,0)<<L" %"
         <<L"\n"<<(c.customZones.empty()?L"Cadre automatique":L"Zones personnalisées");
        nl::ui::setText(setupSummary,s.str().c_str());
    }catch(...){nl::ui::setText(statState,L"À vérifier");}
}
// Row labels belong to the strip view; the screen view draws its own captions.
void applyPreviewShape(){
    const bool screen=screenShapedPreview();
    // The screen view uses the whole card: row labels and the detail line make room
    // (the clicked LED is written inside the right screen).
    if(page==0)for(auto h:{previewBeforeLabel,previewAfterLabel,previewDetail})ShowWindow(h,screen?SW_HIDE:SW_SHOW);
    RECT r=contentRect({252,292,812,612});InvalidateRect(mainWindow,&r,FALSE);
}
void showPage(int next){
    page=next;
    const wchar_t* titles[]{L"Tableau de bord",L"Installation",L"Couleurs",L"Capture",L"Suivi en jeu",L"Bien démarrer"};
    const wchar_t* subtitles[]{L"La lumière de ton écran, au rythme de ton jeu.",L"Connecte le contrôleur et fais correspondre le cadre au ruban.",L"Retrouve les teintes et les nuances de ton image.",L"Ajuste la zone analysée et le coût de la capture.",L"Mesure les FPS du jeu et affiche-les sans toucher aux LED.",L"Quelques repères pour régler et vérifier ton Ambilight."};
    nl::ui::setText(pageTitle,titles[page]);nl::ui::setText(pageSubtitle,subtitles[page]);
    for(int i=0;i<6;++i){for(auto h:pageControls[i])ShowWindow(h,i==page?SW_SHOW:SW_HIDE);nl::ui::style(navigation[i],i==page?2:4);InvalidateRect(navigation[i],nullptr,FALSE);}
    ShowWindow(helpText,page>=1&&page<=3?SW_SHOW:SW_HIDE);ShowWindow(helpTitle,page>=1&&page<=3?SW_SHOW:SW_HIDE);
    const wchar_t* introductions[]{
        L"Clique un paramètre pour lire son rôle et un exemple.",
        L"Cette page relie Nullight à ton ruban.\n\nChoisis USB / Adalight pour ton contrôleur, puis son port COM et le débit prévu par son firmware.\n\nDisposition règle quelle zone de l'image est associée à chaque LED.\n\nClique dans un champ pour son explication.",
        L"Ces réglages changent la lumière du ruban, pas l'image de l'écran.\n\nLuminosité règle la puissance globale. Gamma règle surtout les tons moyens. Les gains équilibrent le rouge, le vert et le bleu.\n\nChange un seul réglage à la fois et compare la même scène.",
        L"Profondeur : largeur de la bande analysée près des bords.\n\nCadences, précision et lissage : fréquence d'analyse, fréquence d'envoi au ruban et douceur des changements. Ce ne sont pas les FPS du jeu.\n\nMarges : bandes ignorées avec le cadre automatique. Avec tes zones personnalisées, utilise Disposition."
    };
    nl::ui::setText(helpText,introductions[page>=1&&page<=3?page:0]);
    refreshSummary();InvalidateRect(mainWindow,nullptr,TRUE);
    if(page==0&&previewShape)applyPreviewShape();
    syncMonitor();
}
void createInterface(){
    nl::ui::initialize();nl::ui::darkTitle(mainWindow);nl::ui::setMotionEnabled(setting(L"animatedTheme",L"0")==L"1"); // Still background by default: no continuous repaint.
    font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    titleFont=CreateFontW(-30,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    auto brand=control(L"STATIC",L"N",0,24,31,44,44);sidebarBrand=brand;nl::ui::setBackdrop(brand,false);SendMessageW(brand,WM_SETFONT,reinterpret_cast<WPARAM>(titleFont),TRUE);
    sidebarSubtitle=control(L"STATIC",L"AMBIANCE EN JEU",0,26,80,173,26);ShowWindow(sidebarSubtitle,SW_HIDE);
    const wchar_t* nav[]{L"Tableau de bord",L"Installation",L"Couleurs",L"Capture",L"Suivi en jeu",L"Aide"};
    for(int i=0;i<6;++i){navigation[i]=button(nav[i],12,146+i*54,48,200+i,4);SetPropW(navigation[i],L"nlCompact",reinterpret_cast<HANDLE>(1));nl::ui::tooltip(navigation[i],nav[i]);}
    sidebarFooter=control(L"STATIC",NULLIGHT_VERSION_W L"  •  Version de test\n\nCapture GPU\nFond animé",0,26,657,167,105);ShowWindow(sidebarFooter,SW_HIDE);
    pageTitle=control(L"STATIC",L"",0,232,30,920,42);nl::ui::setBackdrop(pageTitle,false);SendMessageW(pageTitle,WM_SETFONT,reinterpret_cast<WPARAM>(titleFont),TRUE);
    pageSubtitle=control(L"STATIC",L"",0,234,79,916,26);nl::ui::setBackdrop(pageSubtitle,false);
    helpTitle=control(L"STATIC",L"COMPRENDRE CE RÉGLAGE",0,880,143,252,32);
    helpText=control(L"STATIC",L"",0,880,190,248,421);nl::ui::setHelpTarget(helpText);
    // Geometry and timing live in the dedicated editors; retain their persisted fields.
    for(size_t i=0;i<10;++i){auto& f=fields[i];f.control=control(L"EDIT",setting(f.key,f.initial).c_str(),0,0,0,1,1);ShowWindow(f.control,SW_HIDE);}
    buildingPage=0;
    label(L"RUBAN CONFIGURÉ",252,140,250);label(L"CAPTURE DEMANDÉE",568,140,250);label(L"ÉTAT",884,140,244);
    statLeds=control(L"STATIC",L"",0,252,166,250,46);statCapture=control(L"STATIC",L"",0,568,166,250,46);statState=control(L"STATIC",L"",0,884,166,244,46);
    for(auto h:{statLeds,statCapture,statState})SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(titleFont),TRUE);
    label(L"APERÇU DES COULEURS",252,263,190);
    previewShape=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,452,255,160,160,113);
    for(const auto* s:{L"En bande",L"Forme d'écran"})SendMessageW(previewShape,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
    SendMessageW(previewShape,CB_SETCURSEL,setting(L"previewShape",L"0")==L"1"?1:0,0);
    nl::ui::tooltip(previewShape,L"En bande : toutes les LED à la suite, haut → droite → bas → gauche. Forme d'écran : deux écrans au format de ton moniteur ; à gauche chaque zone à sa place avec la couleur capturée, à droite les LED autour de l'écran avec leur couleur estimée sur le mur.");
    {auto help=button(L"?",776,255,36,110);nl::ui::tooltip(help,L"À quoi sert l'aperçu des couleurs : clique pour l'explication.");}
    previewTransitions=control(L"BUTTON",L"Voir le lissage",BS_AUTOCHECKBOX|WS_TABSTOP,622,259,145,23,111);
    nl::ui::tooltip(previewTransitions,L"Décoché : avant/après sur la même image, pour comparer seulement les réglages de couleur. Coché : montre aussi les transitions réelles ; des teintes de l'image précédente peuvent alors rester brièvement en bas. Cela ne change pas l'éclairage.");
    auto imageLabel=control(L"STATIC",L"Sur ton écran",0,252,342,145,26);previewBeforeLabel=imageLabel;
    nl::ui::tooltip(imageLabel,L"Couleurs moyennes des zones capturées, avant calibration. Parcours : haut → droite → bas → gauche. Les fenêtres visibles font partie de la capture.");
    auto ledLabel=control(L"STATIC",L"Après réglages",0,252,422,145,26);
    previewAfterLabel=ledLabel;
    nl::ui::tooltip(ledLabel,L"Comparaison sur la même image après calibration. Coche Voir le lissage pour inclure les transitions, qui peuvent garder brièvement une ancienne couleur. Il s'agit d'une estimation, pas d'une mesure des LED ni du mur.");
    previewDetail=control(L"STATIC",L"Même image sur les deux lignes · clique une case pour voir sa LED.",0,252,482,560,27);
    label(L"Mode",252,627,105);
    modeControl=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,365,622,275,300,115);
    lightingButton=button(L"Effets…",652,620,160,114);
    nl::ui::tooltip(lightingButton,L"Couleur fixe : choisis la couleur du ruban. Effet lumineux : crée et règle tes effets (respiration, arc-en-ciel, comète, feu…), avec un aperçu animé. Le ruban suit tes réglages en direct quand il est déjà en mode éclairage.");
    for(const auto* s:{L"Capture écran",L"Couleur fixe",L"Effet lumineux",L"Mire rouge",L"Mire verte",L"Mire bleue",L"Mire blanche",L"Mire LED mobile / sens du ruban",L"Repérer LED 1 (blanche)",L"Sens : LED 1 rouge, LED 2 verte"})SendMessageW(modeControl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
    loadEffects();
    {int saved=0;try{saved=std::stoi(setting(L"mode",L"0"));}catch(...){}SendMessageW(modeControl,CB_SETCURSEL,saved>=0&&saved<=2?saved:0,0);} // Test patterns are never restored.
    updateLightingButton();nl::ui::helpForLabel(modeControl,L"Mode");
    label(L"TON PROFIL",880,256,248);setupSummary=control(L"STATIC",L"",0,880,284,248,158);
    label(L"SUIVI DE LA CAPTURE",880,476,248);
    statusWindow=control(L"STATIC",L"Prêt. Vérifie le port et le débit, puis applique tes réglages pour démarrer.",0,880,504,248,158);
    nl::ui::tooltip(statusWindow,L"État en direct de la capture et de l'envoi. « Envoyées » signifie que Windows a accepté les données : la réception par le contrôleur n'est pas confirmée.");
    // Both side cards use a 14 px font so their lines stay short.
    {static HFONT sideFont=CreateFontW(-14,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
     for(auto h:{statusWindow,setupSummary})SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(sideFont),TRUE);}
    buildingPage=1;
    label(L"CONNEXION ET CONTRÔLEUR",256,143,370);
    button(L"Actualiser",682,134,128,104);
    label(L"Connexion",256,192,345);protocolControl=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,620,187,190,180);
    for(const auto* s:{L"Simulation",L"WLED / DDP réseau",L"USB / Adalight"})SendMessageW(protocolControl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
    int protocol=0;try{protocol=std::stoi(setting(L"protocol",L"0"));}catch(...){}
    SendMessageW(protocolControl,CB_SETCURSEL,protocol>=0&&protocol<=2?protocol:0,0);nl::ui::helpForLabel(protocolControl,L"Connexion");
    fieldAt(19,238,L"Port USB");fieldAt(20,289,L"Débit USB du firmware");fieldAt(18,340);
    label(L"Ordre des couleurs",256,396,345);orderControl=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,620,391,190,180);
    for(const auto* s:{L"RGB",L"GRB",L"BGR",L"RBG",L"GBR",L"BRG"})SendMessageW(orderControl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
    int order=0;try{order=std::stoi(setting(L"order",L"0"));}catch(...){}
    SendMessageW(orderControl,CB_SETCURSEL,order>=0&&order<=5?order:0,0);nl::ui::helpForLabel(orderControl,L"Ordre des couleurs");
    label(L"PLACEMENT DU RUBAN",256,462,530);
    auto layout=button(L"Configurer la disposition des LED…",256,500,554,106);
    nl::ui::tooltip(layout,L"Nombre de LED par côté, première LED, sens, aperçu numéroté et édition de chaque zone. Convention : écran vu de face. L'ouverture de cet éditeur arrête la capture et envoie le noir aux LED.");
    label(L"Repère LED 1 en rouge et LED 2 en vert depuis le mode de test\ndu tableau de bord pour vérifier le sens physique du ruban.",256,558,554,63);
    buildingPage=2;
    label(L"LUMINOSITÉ ET ÉQUILIBRE",256,143,554);
    fieldAt(10,190,L"Luminosité (%)");fieldAt(11,240);fieldAt(12,290,L"Gain rouge (0 à 3)");fieldAt(13,340,L"Gain vert (0 à 3)");fieldAt(14,390,L"Gain bleu (0 à 3)");fieldAt(15,440,L"Seuil noir linéaire (%)");
    auto colors=button(L"Calibration avancée…",256,500,554,107);
    nl::ui::tooltip(colors,L"Saturation, gamma par canal et contraste naturel. Conserve tes valeurs actuelles pendant les comparaisons. L'ouverture de cet éditeur arrête la capture et envoie le noir aux LED.");
    label(L"Commence avec les gains et la saturation à 1.\nCompare une scène fixe et change un seul réglage à la fois.",256,558,554,63);
    buildingPage=3;
    label(L"SOURCE ET ZONES DE CAPTURE",256,143,554);
    label(L"Écran source",256,185,554);monitorControl=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,256,216,554,240);nl::ui::helpForLabel(monitorControl,L"Écran source");
    auto depth=button(L"Profondeur des bords…",256,274,554,109);nl::ui::helpForLabel(depth,L"Profondeur de capture");
    label(L"Règle la distance lue vers le centre, séparément sur les deux axes.",256,322,554,27);
    auto perf=button(L"Cadences, précision et lissage…",256,367,554,108);nl::ui::tooltip(perf,L"Choisis combien de fois l'écran est analysé, combien de messages sont envoyés au ruban et à quelle vitesse il passe d'une couleur à l'autre. Ces réglages ne sont pas les FPS du jeu.");
    fieldAt(16,443,L"Marge gauche / droite (%)");fieldAt(17,493,L"Marge haut / bas (%)");fieldAt(21,543,L"Blanc HDR (nits, expérimental)");
    blackBarsToggle=control(L"BUTTON",L"Détecter les bandes noires (4 côtés)",BS_AUTOCHECKBOX|WS_TABSTOP,256,592,554,25,126);
    SendMessageW(blackBarsToggle,BM_SETCHECK,setting(L"blackBars",L"0")==L"1"?BST_CHECKED:BST_UNCHECKED,0);
    nl::ui::tooltip(blackBarsToggle,L"Films en 21:9, vidéos 4:3, jeux avec bandes : les bandes noires en haut, en bas et sur les côtés sont repérées en continu, et les LED lisent seulement l'image. Une nouvelle bande doit rester stable 1,5 s avant d'être retirée ; le retour au plein écran prend 0,3 s. Les scènes sombres, les sous-titres et les logos dans une bande ne changent rien. Avec cette option, laisse les marges à 0 %. Les marges sont grisées avec des zones personnalisées.");
    buildingPage=4;
    label(L"OVERLAY EN JEU",256,143,554);
    overlayToggle=control(L"BUTTON",L"Afficher l'overlay FPS par-dessus le jeu",BS_AUTOCHECKBOX|WS_TABSTOP,256,183,554,25,120);
    SendMessageW(overlayToggle,BM_SETCHECK,setting(L"overlay",L"0")==L"1"?BST_CHECKED:BST_UNCHECKED,0);
    nl::ui::tooltip(overlayToggle,L"Petit panneau toujours au premier plan : FPS du jeu, 1 % bas, temps d'image, images de l'écran, cadence de capture et des LED. Il laisse passer les clics et n'est jamais lu par la capture des LED.");
    label(L"Écran de l'overlay",256,228,345);
    overlayMonitorControl=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,620,223,190,240,121);nl::ui::tooltip(overlayMonitorControl,L"N'importe quel écran branché, quelle que soit sa taille ou sa résolution.");
    label(L"Position",256,279,345);
    overlayCornerControl=control(WC_COMBOBOXW,L"",CBS_DROPDOWNLIST|WS_TABSTOP,620,274,190,180,122);
    for(const auto* s:{L"En haut à gauche",L"En haut à droite",L"En bas à gauche",L"En bas à droite"})SendMessageW(overlayCornerControl,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s));
    {int corner=0;try{corner=std::stoi(setting(L"overlayCorner",L"0"));}catch(...){}SendMessageW(overlayCornerControl,CB_SETCURSEL,corner>=0&&corner<=3?corner:0,0);}
    label(L"Invisible pour les LED et les captures d'écran. Les jeux en plein écran exclusif\ncachent toute fenêtre : préfère le mode « fenêtré sans bordure ».",256,318,554,48);
    const bool elevated=nl::processElevated();
    elevateButton=button(elevated?L"FPS du jeu activés (mode administrateur)":L"Activer les FPS du jeu (relance en administrateur)…",256,380,554,123);EnableWindow(elevateButton,!elevated);
    nl::ui::tooltip(elevateButton,L"Les FPS sont lus dans le journal d'événements de Windows (ETW), comme PresentMon, sans rien injecter dans le jeu. Windows réserve cette lecture aux administrateurs. DirectX 9 à 12, Vulkan et OpenGL (ces deux derniers par les événements du pilote).");
    label(L"Sans administrateur, l'overlay affiche quand même les images de l'écran\ncapturé et les cadences de Nullight.",256,426,554,48);
    label(L"FENÊTRE",256,497,554);
    trayToggle=control(L"BUTTON",L"Fermer la fenêtre = réduire dans la zone de notification",BS_AUTOCHECKBOX|WS_TABSTOP,256,535,554,25,124);
    SendMessageW(trayToggle,BM_SETCHECK,setting(L"closeToTray",L"1")==L"1"?BST_CHECKED:BST_UNCHECKED,0);
    nl::ui::tooltip(trayToggle,L"La croix cache Nullight près de l'horloge et les LED continuent. Clic sur l'icône pour rouvrir, clic droit pour démarrer, arrêter ou quitter.");
    label(L"Clic sur l'icône près de l'horloge pour rouvrir, clic droit pour quitter.",256,570,554,44);
    label(L"EN DIRECT",880,143,248);
    telemetryText=control(L"STATIC",L"",0,880,183,248,190);
    overlayState=control(L"STATIC",L"",0,880,400,248,140);
    ringToggle=control(L"BUTTON",L"Pastilles LED à l'écran",BS_AUTOCHECKBOX|WS_TABSTOP,880,556,248,25,125);
    nl::ui::tooltip(ringToggle,L"Affiche une pastille par LED le long des bords de l'écran capturé, dans la couleur qu'elle émet en ce moment. Invisible pour la capture : les LED ne la voient pas. Outil de réglage, à couper pour jouer.");
    label(L"Clic sur une case de l'aperçu : sa zone s'affiche à l'écran.",880,588,248,48);
    buildingPage=5;
    label(L"01   INSTALLER LE RUBAN",258,147,400);
    label(L"Dans Installation, choisis la connexion, le port et le débit attendus par ton contrôleur. Configure ensuite la disposition. Le cadre est toujours représenté avec l'écran vu de face.\n\nUtilise les mires rouge, verte et bleue pour vérifier l'ordre RGB, puis les repères LED 1 / LED 2 pour le départ et le sens.",258,191,425,145);
    label(L"02   RETROUVER LES BONNES TEINTES",258,368,425);
    label(L"Dans Capture, une faible profondeur évite de prendre les couleurs trop loin des bords. Dans Couleurs, garde ton gamma actuel pour comparer sans changer plusieurs réglages.\n\nConserve les gains et les gamma par canal à 1 au départ. Le contraste naturel reste facultatif : 0 le désactive.",258,412,425,155);
    label(L"03   JOUER ET VÉRIFIER",715,147,400);
    label(L"Applique et démarre, puis réduis la fenêtre pour jouer. L'aperçu et le suivi visuel sont suspendus quand la fenêtre est réduite ; la capture et l'éclairage continuent.\n\nLe fond animé se met en pause lorsque Nullight passe à l’arrière-plan ou est réduit. Une cadence de capture de 15 ou 30 images/s peut suffire ; la sortie LED reste lissée à sa propre cadence.",715,191,409,200);
    label(L"04   PARTAGER UN RETOUR",715,401,400);
    label(L"Utilise Exporter le diagnostic, puis note la scène, le réglage et ce qui te semble incorrect. Une capture d'écran aide à comparer les zones de l'image.\n\nL'aperçu LED est une estimation. Le rendu du ruban, les reflets du mur et les FPS du jeu restent à vérifier chez toi.",715,445,409,149);
    auto motion=control(L"BUTTON",L"Animer le fond Nebula",BS_AUTOCHECKBOX|WS_TABSTOP,715,610,409,25,112);SendMessageW(motion,BM_SETCHECK,nl::ui::motionEnabled()?BST_CHECKED:BST_UNCHECKED,0);nl::ui::tooltip(motion,L"Anime les aurores du fond quand Nullight est au premier plan. En arrière-plan ou réduit, le décor est figé pour économiser les ressources. Décocher conserve un décor fixe. Ce réglage ne modifie pas la capture ni les LED.");
    buildingPage=-1;
    auto start=button(L"Appliquer et démarrer",252,703,244,101,1);nl::ui::tooltip(start,L"Enregistre les réglages, ouvre la sortie puis démarre la capture. Si le contrôleur est inaccessible, la capture ne démarre pas.");
    auto stop=button(L"Arrêter et éteindre",508,703,232,102,3);nl::ui::tooltip(stop,L"Arrête la capture et tente d'envoyer une trame noire avant de fermer la connexion. L'extinction physique dépend du contrôleur.");
    auto mire=button(L"Mire écran",752,703,170,105);nl::ui::tooltip(mire,L"Ouvre quatre zones colorées sur le moniteur capturé, après démarrage en mode Capture écran. Échap ou clic ferme la mire.");
    auto report=button(L"Exporter le diagnostic",934,703,198,103);nl::ui::tooltip(report,L"Enregistre la configuration et les compteurs techniques dans un fichier texte à côté du logiciel. Il ne mesure pas les FPS du jeu ni les LED physiques.");
}
void paintDashboard(HDC dc,int width,int height){
    nl::ui::backgroundPaint(dc,width,height);nl::ui::sidebar(dc,{0,0,sidebarOpen?208:72,height});
    if(page==0){for(auto r:{RECT{232,120,520,224},RECT{548,120,836,224},RECT{864,120,1152,224},RECT{232,242,836,666},RECT{860,242,1152,446},RECT{860,462,1152,666}})nl::ui::card(dc,contentRect(r));}
    else if(page<=4){nl::ui::card(dc,contentRect({232,120,836,642}));nl::ui::card(dc,contentRect({860,120,1152,642}));}
    else nl::ui::card(dc,contentRect({232,120,1152,642}));
    nl::ui::card(dc,contentRect({232,684,1152,765}));
}
