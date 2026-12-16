#include "hud.hpp"
#include <string_view>

namespace hud {
Language languageFromCode(const wstring& code){
    for(size_t i=0;i<std::size(locales);++i)
        if(code==locales[i].code)return Language(i);
    return Language::English;
}

namespace {
// English keys in ordinal order. Columns follow locales in hud.hpp.
// This table and the settings are the only language resources the EXE needs.
using Row=std::array<const wchar_t*,std::size(locales)>;
constexpr Row strings[]{
    {L" / 30s",L" / 30秒",L" / 30초",L" / 30秒",L" / 30s",L" / 30s",L" / 30s"},
    {L"%d miles",L"%d マイル",L"%d마일",L"%d 英里",L"%d millas",L"%d Meilen",L"%d miles"},
    {L"%u aircraft  ·  %02d:%02d",L"航空機 %u 機  ·  %02d:%02d",L"항공기 %u대  ·  %02d:%02d",L"飞机 %u 架  ·  %02d:%02d",L"Aviones %u  ·  %02d:%02d",L"Flugzeuge %u  ·  %02d:%02d",L"Avions %u  ·  %02d:%02d"},
    {L"%u nearby  ·  %ls",L"付近の打ち上げ %u 件  ·  %ls",L"주변 발사 %u건  ·  %ls",L"附近 %u 次  ·  %ls",L"En la zona %u  ·  %ls",L"In der Nähe %u  ·  %ls",L"À proximité %u  ·  %ls"},
    {L"&About && credits",L"このアプリについて(&A)",L"정보 및 제작진(&A)",L"关于与致谢(&A)",L"Acerca &de y créditos",L"Ü&ber das Programm",L"À &propos et crédits"},
    {L"&Corner",L"配置する隅(&C)",L"고정 위치(&C)",L"停靠位置(&C)",L"&Esquina",L"Ec&ke",L"&Coin"},
    {L"&Hold layout",L"配置を固定(&H)",L"배치 고정(&L)",L"固定布局(&L)",L"&Fijar distribución",L"Layout &halten",L"&Figer la disposition"},
    {L"&Next reading",L"次の項目(&N)",L"다음 항목(&N)",L"下一项读数(&N)",L"&Siguiente lectura",L"&Nächster Messwert",L"Mesure &suivante"},
    {L"&Quit",L"終了(&Q)",L"종료(&Q)",L"退出(&Q)",L"Sali&r",L"Be&enden",L"&Quitter"},
    {L"&Resume shuffle",L"シャッフルを再開(&R)",L"섞기 재개(&R)",L"恢复随机排列(&R)",L"&Reanudar rotación",L"Wechsel &fortsetzen",L"Reprendre la ro&tation"},
    {L"&Settings…",L"設定(&S)…",L"설정(&S)…",L"设置(&S)…",L"&Ajustes…",L"&Einstellungen…",L"&Réglages…"},
    {L"30s AVG",L"30秒平均",L"30초 평균",L"30秒平均",L"MEDIA 30s",L"Ø 30s",L"MOY. 30s"},
    {L"30s MIN",L"30秒最小",L"30초 최소",L"30秒最低",L"MÍN. 30s",L"MIN. 30s",L"MIN. 30s"},
    {L"30s PEAK",L"30秒最大",L"30초 최대",L"30秒峰值",L"PICO 30s",L"MAX. 30s",L"PIC 30s"},
    {L"7-DAY",L"週間",L"주간",L"7天",L"7 DÍAS",L"7 TAGE",L"7 JOURS"},
    {L"7d HIGH",L"週間最高",L"주간 최고",L"周最高",L"MÁX. 7d",L"MAX. 7T",L"MAX. 7j"},
    {L"7d LOW",L"週間最低",L"주간 최저",L"周最低",L"MÍN. 7d",L"MIN. 7T",L"MIN. 7j"},
    {L"7d RAIN",L"週間降水",L"주간 강수",L"周降水",L"LLUVIA 7d",L"REGEN 7T",L"PLUIE 7j"},
    {L"AC",L"外部電源",L"외부 전원",L"交流电",L"RED",L"NETZ",L"SECTEUR"},
    {L"ADAPTER",L"アダプター",L"어댑터",L"适配器",L"ADAPTADOR",L"ADAPTER",L"ADAPTATEUR"},
    {L"AIR TRAFFIC",L"航空情報",L"항공 교통",L"空中交通",L"TRÁFICO",L"FLUGVERKEHR",L"TRAFIC"},
    {L"AWAITING DATA",L"データ待機中",L"데이터 대기 중",L"等待数据",L"ESPERANDO DATOS",L"WARTE AUF DATEN",L"ATTENTE DE DONNÉES"},
    {L"About Evangelion HUD",L"Evangelion HUD について",L"Evangelion HUD 정보",L"关于 Evangelion HUD",L"Acerca de Evangelion HUD",L"Über Evangelion HUD",L"À propos d’Evangelion HUD"},
    {L"Aircraft",L"航空機",L"항공기",L"飞机",L"Aviones",L"Flüge",L"Avions"},
    {L"Anchor corner",L"配置する隅",L"고정 위치",L"停靠位置",L"Esquina",L"Bildschirmecke",L"Coin d’ancrage"},
    {L"Appearance",L"外観",L"모양",L"外观",L"Apariencia",L"Darstellung",L"Apparence"},
    {L"BAT",L"電池",L"전지",L"电池",L"BAT",L"AKKU",L"BAT"},
    {L"BATTERY",L"バッテリー",L"배터리",L"电池",L"BATERÍA",L"AKKU",L"BATTERIE"},
    {L"BLD",L"ビルド",L"빌드",L"版本",L"COMP",L"BLD",L"VERS"},
    {L"BUSIEST",L"最大負荷",L"최고 부하",L"负载最高",L"MÁS ACTIVO",L"HÖCHSTE LAST",L"PLUS ACTIF"},
    {L"Battery",L"バッテリー",L"배터리",L"电池",L"Batería",L"Akku",L"Batterie"},
    {L"Behind desktop &icons (experimental)",L"デスクトップアイコンの背面に表示（試験機能）(&I)",L"바탕 화면 아이콘 뒤에 표시(실험적)(&I)",L"置于桌面图标后方（实验性）(&I)",L"Detrás de los &iconos (experimental)",L"Hinter Desktops&ymbolen (experimentell)",L"Derrière les &icônes (expérimental)"},
    {L"Bottom left",L"左下",L"왼쪽 아래",L"左下角",L"Abajo a la izquierda",L"Unten links",L"En bas à gauche"},
    {L"Bottom right",L"右下",L"오른쪽 아래",L"右下角",L"Abajo a la derecha",L"Unten rechts",L"En bas à droite"},
    {L"Brightness",L"明るさ",L"밝기",L"亮度",L"Brillo",L"Helligkeit",L"Luminosité"},
    {L"CACHED",L"保存済み",L"저장됨",L"已缓存",L"EN CACHÉ",L"GESPEICHERT",L"EN CACHE"},
    {L"CAUTION",L"警戒",L"주의",L"注意",L"ALERTA",L"ACHTUNG",L"ALERTE"},
    {L"CHARGING",L"充電中",L"충전 중",L"充电中",L"CARGANDO",L"LÄDT",L"EN CHARGE"},
    {L"CLEAR",L"快晴",L"쾌청",L"晴",L"DESPEJADO",L"KLAR",L"DÉGAGÉ"},
    {L"CLOUDY",L"曇り",L"흐림",L"多云",L"NUBLADO",L"BEWÖLKT",L"NUAGEUX"},
    {L"CPU LOAD",L"CPU 使用率",L"CPU 사용률",L"CPU 使用率",L"USO CPU",L"CPU-LAST",L"CHARGE CPU"},
    {L"CPU load",L"CPU 使用率",L"CPU 사용률",L"CPU 使用率",L"Uso de CPU",L"CPU-Auslastung",L"Charge CPU"},
    {L"Cached schedule",L"保存された予定",L"저장된 일정",L"已缓存计划",L"Calendario en caché",L"Gespeicherter Plan",L"Calendrier en cache"},
    {L"Checking air traffic…",L"航空情報を取得中…",L"항공 정보 확인 중…",L"正在获取航班信息…",L"Buscando vuelos…",L"Flugabfrage läuft…",L"Recherche des vols…"},
    {L"Checking the launch schedule…",L"打ち上げ予定を確認中…",L"발사 일정 확인 중…",L"正在查询发射计划…",L"Consultando lanzamientos…",L"Startplan wird abgerufen…",L"Vérification des lancements…"},
    {L"Choose a location",L"場所を選択",L"위치 선택",L"选择位置",L"Elige una ubicación",L"Ort auswählen",L"Choisir un lieu"},
    {L"Choose a matching city from the list.",L"一覧から該当する都市を選択してください。",L"목록에서 도시를 선택하세요.",L"请从列表中选择城市。",L"Elige una ciudad de la lista.",L"Wähle eine Stadt aus der Liste.",L"Choisissez une ville dans la liste."},
    {L"Choose color",L"色を選択",L"색상 선택",L"选择颜色",L"Elegir color",L"Farbe wählen",L"Choisir la couleur"},
    {L"Choose which readings can appear in the grid.",L"グリッドに表示する項目を選んでください。",L"그리드에 표시할 항목을 선택하세요.",L"选择要在网格中显示的读数。",L"Elige las lecturas que aparecerán en la cuadrícula.",L"Wähle die Messwerte für das Raster aus.",L"Choisissez les mesures à afficher dans la grille."},
    {L"City data by GeoNames",L"都市データ提供 GeoNames",L"도시 정보 제공 GeoNames",L"城市数据来自 GeoNames",L"Datos de ciudades de GeoNames",L"Ortsdaten von GeoNames",L"Villes par GeoNames"},
    {L"City or ZIP code",L"都市名・郵便番号",L"도시 또는 우편번호",L"城市或邮政编码",L"Ciudad o código postal",L"Stadt oder PLZ",L"Ville ou code postal"},
    {L"Click t&hrough",L"クリックを透過(&H)",L"클릭 통과(&H)",L"点击穿透(&H)",L"&Permitir clics a través",L"Klicks &durchlassen",L"&Laisser passer les clics"},
    {L"Could not save settings. Changes will last until Quit.",L"設定を保存できません。変更は終了まで有効です。",L"설정을 저장할 수 없습니다. 종료할 때까지 적용됩니다.",L"无法保存设置。更改仅在退出前生效。",L"No se han podido guardar los ajustes. Los cambios durarán hasta que salgas.",L"Speichern fehlgeschlagen. Änderungen gelten bis zum Beenden.",L"Enregistrement impossible. Les réglages seront perdus à la fermeture."},
    {L"Could not update the startup shortcut. Check Evangelion HUD.lnk in shell:startup.",L"起動設定を変更できません。shell:startup の Evangelion HUD.lnk を確認してください。",L"시작 바로 가기를 변경할 수 없습니다. shell:startup에서 Evangelion HUD.lnk를 확인하세요.",L"无法更改启动快捷方式。请检查 shell:startup 中的 Evangelion HUD.lnk。",L"No se pudo cambiar el acceso directo de inicio. Revisa Evangelion HUD.lnk en shell:startup.",L"Die Autostart-Verknüpfung konnte nicht geändert werden. Prüfe Evangelion HUD.lnk in shell:startup.",L"Impossible de modifier le raccourci de démarrage. Vérifiez Evangelion HUD.lnk dans shell:startup."},
    {L"Current location",L"選択中の場所",L"선택한 위치",L"当前位置",L"Ubicación actual",L"Aktueller Ort",L"Lieu actuel"},
    {L"DISK USED",L"ディスク使用率",L"디스크 사용률",L"磁盘使用率",L"USO DISCO",L"BELEGT",L"DISQUE"},
    {L"DRIZZLE",L"霧雨",L"이슬비",L"毛毛雨",L"LLOVIZNA",L"NIESELREGEN",L"BRUINE"},
    {L"Decorative Japanese text",L"装飾用の日本語テキスト",L"장식용 일본어 문구",L"装饰性日文",L"Texto japonés decorativo",L"Japanische Zierschrift",L"Texte japonais décoratif"},
    {L"Display %u   ·   %ld × %ld",L"画面 %u   ·   %ld × %ld",L"화면 %u   ·   %ld × %ld",L"屏幕 %u   ·   %ld × %ld",L"Pantalla %u  ·  %ld × %ld",L"Anzeige %u  ·  %ld × %ld",L"Écran %u  ·  %ld × %ld"},
    {L"Done",L"完了",L"완료",L"完成",L"Listo",L"Fertig",L"Terminé"},
    {L"Download",L"ダウンロード",L"다운로드",L"下载",L"Descarga",L"Download",L"Réception"},
    {L"ENGINE",L"エンジン",L"엔진",L"引擎",L"MOTOR",L"EINHEIT",L"MOTEUR"},
    {L"Edge margin",L"端からの余白",L"가장자리 여백",L"边距",L"Margen",L"Randabstand",L"Marge"},
    {L"Enter at least two characters.",L"2文字以上入力してください。",L"두 글자 이상 입력하세요.",L"请至少输入两个字符。",L"Escribe al menos dos caracteres.",L"Gib mindestens zwei Zeichen ein.",L"Saisissez au moins deux caractères."},
    {L"Evangelion HUD  ·  Right-click for Settings",L"Evangelion HUD  ·  右クリックで設定",L"Evangelion HUD  ·  오른쪽 클릭으로 설정 열기",L"Evangelion HUD  ·  右键打开设置",L"Evangelion HUD  ·  Clic derecho para ver los ajustes",L"Evangelion HUD  ·  Rechtsklick für Einstellungen",L"Evangelion HUD  ·  Clic droit pour les réglages"},
    {L"FAIR",L"晴れ",L"맑음",L"晴间多云",L"SOLEADO",L"HEITER",L"ÉCLAIRCIES"},
    {L"FOG",L"霧",L"안개",L"雾",L"NIEBLA",L"NEBEL",L"BROUILLARD"},
    {L"FREE",L"空き",L"여유",L"可用",L"LIBRE",L"FREI",L"LIBRE"},
    {L"Fade between readings",L"切り替え時にフェード",L"전환 시 페이드 효과",L"切换时淡入淡出",L"Fundido entre lecturas",L"Messwerte überblenden",L"Fondu entre les mesures"},
    {L"Find a city or postal code",L"都市名または郵便番号で検索",L"도시 또는 우편번호 검색",L"搜索城市或邮政编码",L"Buscar ciudad o código postal",L"Stadt oder Postleitzahl suchen",L"Rechercher une ville ou un code postal"},
    {L"Flight data rate limited",L"取得回数の上限です",L"요청 한도 초과",L"已达到请求上限",L"Límite de consultas",L"Anfragelimit erreicht",L"Limite de requêtes atteinte"},
    {L"Flight data unavailable",L"航空情報を取得できません",L"항공 정보 없음",L"无法获取航班信息",L"Datos no disponibles",L"Keine Flugdaten",L"Données indisponibles"},
    {L"Flight grid",L"航空機グリッド",L"항공기 격자",L"航班网格",L"Mapa de vuelos",L"Flugraster",L"Grille des vols"},
    {L"Forecast unavailable",L"予報を取得できません",L"예보를 가져올 수 없음",L"预报暂不可用",L"Pronóstico no disponible",L"Vorhersage nicht verfügbar",L"Prévisions indisponibles"},
    {L"Forecast unavailable. Next check in an hour.",L"予報を取得できません。1時間後に再試行します。",L"예보를 가져올 수 없습니다. 한 시간 후 다시 시도합니다.",L"无法获取预报。一小时后重试。",L"Sin pronóstico. Nuevo intento en una hora.",L"Keine Vorhersage. Neuer Versuch in einer Stunde.",L"Prévisions indisponibles. Nouvel essai dans une heure."},
    {L"Forecast updated at %02d:%02d. Hourly updates. Rain shows each day's highest hourly chance.",L"予報は毎時更新（%02d:%02d）。降水確率は各日の時間別の最大値です。",L"매시간 갱신 (%02d:%02d). 강수 확률은 각 날짜의 시간대별 최댓값입니다.",L"每小时更新（%02d:%02d）。降水概率为每天各小时的最高值。",L"Actualizado a las %02d:%02d. Cada hora. Lluvia indica la mayor probabilidad horaria de cada día.",L"Stand %02d:%02d Uhr. Stündlich aktualisiert. Regen zeigt den höchsten Stundenwert pro Tag.",L"Mise à jour à %02d:%02d puis chaque heure. Pluie indique le maximum horaire de chaque jour."},
    {L"GO",L"確定",L"확정",L"确认",L"LISTO",L"FREI",L"PRÊT"},
    {L"GPU LOAD",L"GPU 使用率",L"GPU 사용률",L"GPU 使用率",L"USO GPU",L"GPU-LAST",L"CHARGE GPU"},
    {L"GPU load",L"GPU 使用率",L"GPU 사용률",L"GPU 使用率",L"Uso de GPU",L"GPU-Auslastung",L"Charge GPU"},
    {L"H&ide HUD",L"HUD を隠す(&D)",L"HUD 숨기기(&D)",L"隐藏 HUD(&D)",L"&Ocultar HUD",L"HUD aus&blenden",L"&Masquer le HUD"},
    {L"HIGH",L"最高",L"최고",L"最高",L"MÁXIMA",L"HÖCHST",L"MAX."},
    {L"HOLD",L"保留",L"보류",L"暂停",L"PAUSA",L"HALT",L"PAUSE"},
    {L"HUD size",L"HUD サイズ",L"HUD 크기",L"HUD 大小",L"Tamaño del HUD",L"HUD-Größe",L"Taille du HUD"},
    {L"Height",L"高さ",L"높이",L"高度",L"Alto",L"Höhe",L"Hauteur"},
    {L"Hide strip when no launches match",L"該当する打ち上げがないときは帯を隠す",L"해당하는 발사가 없으면 표시줄 숨기기",L"没有匹配的发射时隐藏信息条",L"Ocultar la franja si no hay lanzamientos",L"Leiste ohne passende Starts ausblenden",L"Masquer le bandeau sans lancement correspondant"},
    {L"History graph",L"履歴グラフ",L"기록 그래프",L"历史曲线",L"Gráfico histórico",L"Verlaufskurve",L"Historique"},
    {L"Hourly updates from The Space Devs. Times follow your PC clock. Red marks the final 10 minutes of a confirmed countdown.",L"The Space Devs が毎時更新。時刻は PC の現地時間です。確定した打ち上げの10分前から赤く表示します。",L"The Space Devs에서 매시간 갱신합니다. PC 시간 기준이며 확정된 발사 10분 전부터 빨간색으로 표시합니다.",L"数据来自 The Space Devs，每小时更新。时间以电脑时钟为准。已确认的倒计时最后 10 分钟显示为红色。",L"The Space Devs actualiza cada hora. Hora del PC. En rojo los últimos 10 min de la cuenta confirmada.",L"The Space Devs · Stündlich in PC-Ortszeit. Die letzten 10 Min. vor bestätigten Starts sind rot.",L"The Space Devs · Chaque heure, heure du PC. Les 10 dernières minutes d’un départ confirmé sont rouges."},
    {L"IDLE",L"待機",L"유휴",L"空闲",L"INAC",L"RUHE",L"INAC"},
    {L"IDLE TIME",L"待機時間",L"유휴 시간",L"空闲时间",L"INACTIVIDAD",L"LEERLAUF",L"INACTIVITÉ"},
    {L"Idle time",L"アイドル時間",L"유휴 시간",L"空闲时间",L"Inactividad",L"Leerlaufzeit",L"Inactivité"},
    {L"Keep at least one reading on.",L"少なくとも1項目を有効にしてください。",L"항목을 하나 이상 켜 두세요.",L"请至少保留一项读数。",L"Mantén al menos una lectura activa.",L"Lass mindestens einen Messwert aktiv.",L"Gardez au moins une mesure activée."},
    {L"LAUNCH",L"打ち上げ",L"발사",L"发射",L"VUELO",L"START",L"VOL"},
    {L"LAUNCHES",L"打ち上げ",L"발사 일정",L"发射计划",L"LANZAMIENTOS",L"STARTS",L"LANCEMENTS"},
    {L"LOADING SCHEDULE",L"予定を読み込み中",L"일정 불러오는 중",L"正在加载计划",L"CARGANDO CALENDARIO",L"STARTPLAN WIRD GELADEN",L"CHARGEMENT DU CALENDRIER"},
    {L"LOW",L"最低",L"최저",L"最低",L"MÍNIMA",L"TIEFST",L"MIN."},
    {L"Language",L"言語",L"언어",L"语言",L"Idioma",L"Sprache",L"Langue"},
    {L"Launches",L"打ち上げ",L"발사",L"发射",L"Lanzamientos",L"Starts",L"Lancements"},
    {L"Let clicks pass through the HUD",L"クリックを HUD の背後に通す",L"HUD 뒤의 항목 클릭 허용",L"允许鼠标点击穿透 HUD",L"Permitir clics a través del HUD",L"Klicks durch das HUD zulassen",L"Laisser les clics traverser le HUD"},
    {L"Local clock",L"現地時刻",L"현지 시각",L"本地时间",L"Hora local",L"Ortszeit",L"Heure locale"},
    {L"Local disk",L"ローカル",L"로컬 디스크",L"本地磁盘",L"Disco local",L"Laufwerk",L"Disque local"},
    {L"Local drives",L"ローカルドライブ",L"로컬 드라이브",L"本地驱动器",L"Discos locales",L"Lokale Laufwerke",L"Disques locaux"},
    {L"Looking up cities…",L"都市を検索中…",L"도시 검색 중…",L"正在搜索城市…",L"Buscando ciudades…",L"Städte werden gesucht…",L"Recherche de villes…"},
    {L"MEMORY",L"メモリ使用率",L"메모리",L"内存",L"MEMORIA",L"SPEICHER",L"MÉMOIRE"},
    {L"MI",L"マイル",L"마일",L"英里",L"MI",L"MI",L"MI"},
    {L"MUTED",L"ミュート",L"음소거",L"静音",L"SILENCIO",L"STUMM",L"MUET"},
    {L"Memory",L"メモリ",L"메모리",L"内存",L"Memoria",L"Arbeitsspeicher",L"Mémoire"},
    {L"Monitor",L"モニター",L"모니터",L"显示器",L"Monitor",L"Bildschirm",L"Écran"},
    {L"N",L"北",L"북",L"北",L"N",L"N",L"N"},
    {L"NO INPUT",L"入力なし",L"입력 없음",L"无输入",L"SIN ENTRADA",L"KEINE EINGABE",L"SANS SAISIE"},
    {L"NO UPCOMING MATCHES",L"該当する打ち上げなし",L"해당 발사 일정 없음",L"附近暂无发射",L"SIN LANZAMIENTOS PRÓXIMOS",L"KEINE PASSENDEN STARTS",L"AUCUN LANCEMENT PRÉVU"},
    {L"No aircraft reported",L"付近の航空機なし",L"주변 항공기 없음",L"附近无飞机报告",L"Sin vuelos detectados",L"Keine Flugzeuge gemeldet",L"Aucun avion signalé"},
    {L"No match. Try a city and country code.",L"該当なし。都市名と国コードをお試しください。",L"결과가 없습니다. 도시와 국가 코드를 입력하세요.",L"无匹配结果。请尝试城市名和国家代码。",L"Sin resultados. Prueba con ciudad y código de país.",L"Kein Treffer. Versuche Stadt und Ländercode.",L"Aucun résultat. Essayez une ville et un code pays."},
    {L"No results",L"該当なし",L"결과 없음",L"无结果",L"Sin resultados",L"Keine Ergebnisse",L"Aucun résultat"},
    {L"Now playing",L"再生中",L"재생 중",L"正在播放",L"En reproducción",L"Wiedergabe",L"En lecture"},
    {L"OLD %llum",L"%llu分前",L"%llu분 전",L"%llu分钟前",L"HACE %llum",L"VOR %llum",L"IL Y A %llum"},
    {L"ON",L"有効",L"켜짐",L"开启",L"ACTIVO",L"AN",L"ACTIF"},
    {L"ON HOLD",L"保留中",L"보류 중",L"已暂停",L"EN PAUSA",L"ANGEHALTEN",L"EN PAUSE"},
    {L"ORBITAL",L"軌道投入",L"궤도 발사",L"轨道发射",L"ORBITAL",L"ORBITAL",L"ORBITAL"},
    {L"OS",L"OS",L"OS",L"系统",L"SO",L"OS",L"OS"},
    {L"OUTPUT",L"出力",L"출력",L"输出",L"SALIDA",L"AUSGABE",L"SORTIE"},
    {L"PLAYING",L"再生中",L"재생 중",L"播放中",L"SONANDO",L"MUSIK",L"LECTURE"},
    {L"POWER",L"電源",L"전원",L"电源",L"ENERGÍA",L"STROM",L"SOURCE"},
    {L"PROC",L"処理",L"작업",L"进程",L"PROC",L"PROZ",L"PROC"},
    {L"PROCESSES",L"プロセス数",L"프로세스",L"进程",L"PROCESOS",L"PROZESSE",L"PROCESSUS"},
    {L"Primary color",L"メインカラー",L"기본 색상",L"主色",L"Color principal",L"Hauptfarbe",L"Couleur principale"},
    {L"Primary display",L"メインディスプレイ",L"기본 디스플레이",L"主显示器",L"Pantalla principal",L"Hauptbildschirm",L"Écran principal"},
    {L"Processes",L"プロセス",L"프로세스",L"进程",L"Procesos",L"Prozesse",L"Processus"},
    {L"RAIN",L"雨",L"비",L"雨",L"LLUVIA",L"REGEN",L"PLUIE"},
    {L"RAM USED",L"メモリ使用量",L"메모리 사용량",L"已用内存",L"RAM EN USO",L"RAM BELEGT",L"RAM UTILISÉE"},
    {L"RATE",L"更新",L"주사율",L"刷新",L"TASA",L"FREQ",L"FRÉQ"},
    {L"RECEIVE",L"受信",L"수신",L"接收",L"RECIBIR",L"EMPFANG",L"RÉCEPTION"},
    {L"RES",L"解像度",L"해상도",L"分辨率",L"RES",L"AUFL",L"RÉS"},
    {L"RX / DOWN",L"RX / 受信",L"RX / 수신",L"RX / 接收",L"RX / BAJADA",L"RX / EMPFANG",L"RX / ENTRÉE"},
    {L"Readings",L"計測項目",L"측정 항목",L"读数",L"Lecturas",L"Messwerte",L"Mesures"},
    {L"Reset",L"初期化",L"초기화",L"重置",L"Restaurar",L"Standard",L"Défaut"},
    {L"Rocket launches",L"ロケット打ち上げ",L"로켓 발사",L"火箭发射",L"Lanzamientos",L"Raketenstarts",L"Tirs de fusées"},
    {L"Run at startup",L"サインイン時に起動",L"로그인할 때 실행",L"登录时自动运行",L"Iniciar al iniciar sesión",L"Bei der Anmeldung starten",L"Lancer à l’ouverture de session"},
    {L"S&how HUD",L"HUD を表示(&D)",L"HUD 표시(&D)",L"显示 HUD(&D)",L"&Mostrar HUD",L"HUD ein&blenden",L"&Montrer le HUD"},
    {L"SCHEDULE OFFLINE",L"予定を取得できません",L"일정 오프라인",L"计划暂不可用",L"SIN CONEXIÓN",L"STARTPLAN OFFLINE",L"CALENDRIER HORS LIGNE"},
    {L"SEND",L"送信",L"송신",L"发送",L"ENVIAR",L"SENDEN",L"ENVOI"},
    {L"SESSION",L"セッション",L"세션",L"会话",L"SESIÓN",L"SITZUNG",L"SESSION"},
    {L"SHOWERS",L"にわか雨",L"소나기",L"阵雨",L"CHUBASCOS",L"SCHAUER",L"AVERSES"},
    {L"SNOW",L"雪",L"눈",L"雪",L"NIEVE",L"SCHNEE",L"NEIGE"},
    {L"STORM",L"雷雨",L"뇌우",L"雷雨",L"TORMENTA",L"GEWITTER",L"ORAGE"},
    {L"SYSTEM STATUS",L"システム状態",L"시스템 상태",L"系统状态",L"ESTADO",L"SYSTEMSTATUS",L"ÉTAT SYSTÈME"},
    {L"Schedule unavailable. Retrying in an hour.",L"予定を取得できません。1時間後に再試行します。",L"일정을 불러올 수 없습니다. 한 시간 후에 재시도합니다.",L"无法获取计划。一小时后重试。",L"Calendario no disponible. Se reintentará en una hora.",L"Kein Startplan. Nächster Versuch in einer Stunde.",L"Calendrier indisponible. Nouvel essai dans une heure."},
    {L"Schedule up to date",L"最新の予定",L"최신 일정",L"计划已更新",L"Calendario al día",L"Aktueller Startplan",L"Calendrier à jour"},
    {L"Search",L"検索",L"검색",L"搜索",L"Buscar",L"Suchen",L"Rechercher"},
    {L"Search failed. Check your internet connection.",L"検索に失敗しました。接続を確認してください。",L"검색 실패. 인터넷 연결을 확인하세요.",L"搜索失败。请检查网络连接。",L"Error de búsqueda. Comprueba tu conexión.",L"Suche fehlgeschlagen. Prüfe die Verbindung.",L"Échec de la recherche. Vérifiez votre connexion."},
    {L"Search radius",L"検索半径",L"검색 반경",L"搜索半径",L"Radio de búsqueda",L"Suchradius",L"Rayon de recherche"},
    {L"Search to choose a new location",L"検索して場所を変更",L"검색하여 새 위치 선택",L"搜索并选择新位置",L"Busca una nueva ubicación",L"Neuen Ort suchen",L"Rechercher un nouveau lieu"},
    {L"Segment meter",L"セグメントメーター",L"막대 게이지",L"分段仪表",L"Medidor de barras",L"Segmentanzeige",L"Jauge à segments"},
    {L"Settings",L"設定",L"설정",L"设置",L"Ajustes",L"Einstellungen",L"Réglages"},
    {L"Show local weather",L"現地の天気を表示",L"지역 날씨 표시",L"显示当地天气",L"Mostrar el tiempo local",L"Lokales Wetter anzeigen",L"Afficher la météo locale"},
    {L"Show nearby launches",L"近くの打ち上げを表示",L"주변 발사 일정 표시",L"显示附近的发射",L"Mostrar lanzamientos cercanos",L"Starts in der Nähe anzeigen",L"Afficher les lancements à proximité"},
    {L"Shuffle sections",L"項目の位置をシャッフル",L"항목 위치 섞기",L"随机排列各区域",L"Mezclar secciones",L"Bereiche neu anordnen",L"Mélanger les sections"},
    {L"SpaceX only",L"SpaceX のみ",L"SpaceX만 표시",L"仅限 SpaceX",L"Solo SpaceX",L"Nur SpaceX",L"SpaceX uniquement"},
    {L"Switching pace",L"切り替え間隔",L"전환 간격",L"切换间隔",L"Intervalo de cambio",L"Wechselintervall",L"Intervalle de rotation"},
    {L"System info",L"システム情報",L"시스템 정보",L"系统信息",L"Info del sistema",L"Systeminfos",L"Infos système"},
    {L"TBC",L"仮",L"잠정",L"待确认",L"PROV.",L"VORL.",L"PROV."},
    {L"TBD",L"未定",L"미정",L"待定",L"PEND.",L"OFFEN",L"À FIXER"},
    {L"TENTATIVE",L"暫定",L"잠정",L"暂定",L"PROVISIONAL",L"VORLÄUFIG",L"PROVISOIRE"},
    {L"THR",L"論理",L"스레드",L"线程",L"HIL",L"THR",L"FILS"},
    {L"THREADS",L"スレッド",L"스레드",L"线程",L"HILOS",L"THREADS",L"FILS"},
    {L"TIME TBD",L"時刻未定",L"시간 미정",L"时间待定",L"POR FIJAR",L"ZEIT OFFEN",L"À DÉFINIR"},
    {L"TOTAL",L"合計",L"합계",L"总计",L"TOTAL",L"GESAMT",L"TOTAL"},
    {L"TX / UP",L"TX / 送信",L"TX / 송신",L"TX / 发送",L"TX / SUBIDA",L"TX / SENDEN",L"TX / SORTIE"},
    {L"Top left",L"左上",L"왼쪽 위",L"左上角",L"Arriba a la izquierda",L"Oben links",L"En haut à gauche"},
    {L"Top right",L"右上",L"오른쪽 위",L"右上角",L"Arriba a la derecha",L"Oben rechts",L"En haut à droite"},
    {L"Tracker off. Search for a city or ZIP code to enable it.",L"追跡はオフです。都市名か郵便番号で検索してください。",L"추적이 꺼져 있습니다. 도시나 우편번호를 검색하세요.",L"跟踪已关闭。搜索城市或邮政编码即可启用。",L"Seguimiento desactivado. Busca una ciudad o código postal para activarlo.",L"Ausgeschaltet. Suche nach einer Stadt oder PLZ zum Aktivieren.",L"Suivi désactivé. Cherchez une ville ou un code postal pour l’activer."},
    {L"T−%llud %02llu:%02llu",L"T−%llu日 %02llu:%02llu",L"T−%llu일 %02llu:%02llu",L"T−%llu天 %02llu:%02llu",L"T−%llud %02llu:%02llu",L"T−%lluT %02llu:%02llu",L"T−%lluj %02llu:%02llu"},
    {L"UP",L"稼働",L"가동",L"运行",L"ACT",L"AN",L"ACT"},
    {L"UP %llud %lluh",L"稼働 %llu日 %llu時間",L"가동 %llu일 %llu시간",L"运行 %llu天 %llu时",L"ACT %llud %lluh",L"AN %lluT %lluh",L"ACT %lluj %lluh"},
    {L"UP %lluh %02llum",L"稼働 %llu時間 %02llu分",L"가동 %llu시간 %02llu분",L"运行 %llu时 %02llu分",L"ACT %lluh %02llum",L"AN %lluh %02llum",L"ACT %lluh %02llum"},
    {L"USED",L"使用量",L"사용량",L"已用",L"EN USO",L"BELEGT",L"UTILISÉE"},
    {L"Up to 10 aircraft within 25 miles. Positions refresh every five minutes while the grid is visible.",L"半径25マイル以内の航空機を最大10機表示します。グリッドの表示中は5分おきに位置を更新します。",L"25마일 반경의 항공기를 최대 10대 표시합니다. 격자가 표시되는 동안 5분마다 위치를 갱신합니다.",L"显示 25 英里内最近的 10 架飞机。显示网格时每 5 分钟更新一次位置。",L"Hasta 10 aviones en un radio de 25 millas. Las posiciones se actualizan cada cinco minutos mientras el mapa esté visible.",L"Bis zu 10 Flugzeuge im Umkreis von 25 Meilen. Bei sichtbarem Flugraster werden die Positionen alle fünf Minuten aktualisiert.",L"Jusqu’à 10 avions dans un rayon de 25 miles. Les positions sont mises à jour toutes les cinq minutes quand la grille est visible."},
    {L"Updates when the flight grid is visible.",L"航空機グリッドの表示中に更新します。",L"항공기 격자가 표시될 때 갱신합니다.",L"显示航班网格时更新。",L"Se actualiza al mostrar el mapa de vuelos.",L"Aktualisierung bei sichtbarem Flugraster.",L"Mise à jour quand la grille des vols est visible."},
    {L"Updating forecast…",L"予報を更新中…",L"예보 업데이트 중…",L"正在更新预报…",L"Actualizando el pronóstico…",L"Vorhersage wird aktualisiert…",L"Mise à jour des prévisions…"},
    {L"Upload",L"アップロード",L"업로드",L"上传",L"Subida",L"Upload",L"Envoi"},
    {L"Uptime",L"稼働時間",L"가동 시간",L"运行时间",L"Tiempo activo",L"Betriebszeit",L"Durée d’activité"},
    {L"Use Fahrenheit (°F)",L"華氏（°F）を使用",L"화씨(°F) 사용",L"使用华氏度 (°F)",L"Usar Fahrenheit (°F)",L"Fahrenheit (°F) verwenden",L"Utiliser les degrés Fahrenheit (°F)"},
    {L"VOL",L"音量",L"음량",L"音量",L"VOL",L"TON",L"VOL"},
    {L"VOLUME",L"出力音量",L"볼륨",L"音量",L"VOLUMEN",L"LAUTSTÄRKE",L"VOLUME"},
    {L"Volume",L"音量",L"볼륨",L"音量",L"Volumen",L"Lautstärke",L"Volume"},
    {L"WEATHER",L"天気",L"날씨",L"天气",L"TIEMPO",L"WETTER",L"MÉTÉO"},
    {L"WEATHER PENDING",L"天気を取得中",L"날씨 확인 중",L"正在获取天气",L"CARGANDO TIEMPO",L"WETTERABRUF",L"MÉTÉO EN ATTENTE"},
    {L"WX",L"気象",L"기상",L"气象",L"MET",L"MET",L"MÉT"},
    {L"Weather",L"天気",L"날씨",L"天气",L"Tiempo",L"Wetter",L"Météo"},
    {L"Weather by Open-Meteo.com",L"天気情報提供 Open-Meteo.com",L"날씨 제공 Open-Meteo.com",L"天气数据来自 Open-Meteo.com",L"Tiempo de Open-Meteo.com",L"Wetter von Open-Meteo.com",L"Météo par Open-Meteo.com"},
    {L"Weather data by Open-Meteo. Search sends your query, and forecasts use the selected city's coordinates.",L"天気データ提供元は Open-Meteo です。検索時に検索語を、予報取得時に選択した都市の座標を送信します。",L"Open-Meteo에 검색어와 예보를 받을 도시의 좌표를 전송합니다.",L"天气数据来自 Open-Meteo。搜索时会发送关键词，获取预报时会发送所选城市的坐标。",L"Open-Meteo recibe tu búsqueda y las coordenadas de la ciudad elegida para el pronóstico.",L"Open-Meteo erhält den Suchbegriff und für die Vorhersage die Koordinaten des gewählten Orts.",L"Open-Meteo reçoit votre recherche et les coordonnées de la ville choisie pour les prévisions."},
    {L"Weather is off.",L"天気はオフです。",L"날씨 표시가 꺼져 있습니다.",L"天气已关闭。",L"El tiempo está desactivado.",L"Wetter ist deaktiviert.",L"Météo désactivée."},
    {L"Weekly forecast",L"週間予報",L"주간 예보",L"一周天气",L"Pronóstico semanal",L"Wochenvorhersage",L"Météo sur 7 jours"},
    {L"Width",L"幅",L"너비",L"宽度",L"Ancho",L"Breite",L"Largeur"},
    {L"adsb.lol receives the selected coordinates. The time shown is local to your PC. For display only.",L"選択した地点の座標を adsb.lol に送信します。時刻は PC の現地時間です。観賞用です。",L"선택한 좌표를 adsb.lol에 보냅니다. PC의 현지 시각으로 표시합니다. 감상용입니다.",L"所选地点的坐标会发送至 adsb.lol。时间为电脑本地时间。仅供展示。",L"adsb.lol recibe las coordenadas elegidas. La hora se muestra en la zona local del PC. Solo para visualización.",L"adsb.lol erhält die gewählten Koordinaten. Die Uhrzeit entspricht der Ortszeit des PCs. Nur zur Anzeige.",L"adsb.lol reçoit les coordonnées choisies. L’heure affichée est celle du PC. À titre indicatif uniquement."},
    {L"h",L"時間",L"시간",L"时",L"h",L"h",L"h"},
    {L"min",L"分",L"분",L"分",L"min",L"min",L"min"},
    {L"s",L"秒",L"초",L"秒",L"s",L"s",L"s"},
    {L"~%d min per shuffle",L"約%d分ごと",L"약 %d분마다",L"约每 %d 分钟",L"Cada ~%d min",L"Alle ~%d min",L"Toutes les ~%d min"},
    {L"~%d s per shuffle",L"約%d秒ごと",L"약 %d초마다",L"约每 %d 秒",L"Cada ~%d s",L"Alle ~%d s",L"Toutes les ~%d s"},
    {L"~4 s per shuffle (original)",L"約4秒ごと（初期版）",L"약 4초마다 (초기 버전)",L"约每 4 秒（原版）",L"Cada ~4 s (original)",L"Alle ~4 s (Original)",L"Toutes les ~4 s (origine)"},
    {L"Ⅱ HOLD",L"Ⅱ 固定",L"Ⅱ 고정",L"Ⅱ 固定",L"Ⅱ FIJO",L"Ⅱ HALT",L"Ⅱ FIXE"},
};

// Validate the printf arguments before translated strings reach swprintf.
constexpr bool validTable(){
    for(size_t i=0;i<std::size(strings);++i){
        const auto& row=strings[i];
        if(i && std::wstring_view(strings[i-1][0])>=row[0])return false;
        for(auto text:row){
            if(!text||!*text)return false;
            auto key=row[0];
            while(true){
                while(*key && *key!=L'%')++key;
                while(*text && *text!=L'%')++text;
                if(!*key && !*text)break;
                if(!*key || !*text)return false;
                do{
                    if(!*key || *key!=*text)return false;
                    ++key;++text;
                }while(*key==L'l'||(*key>=L'0'&&*key<=L'9'));
                if(!*key || *key++!=*text++)return false;
            }
        }
    }
    return true;
}
static_assert(validTable(),"Check translation order, missing entries or format arguments");
}

const wchar_t* Config::tr(const wchar_t* key) const {
    if(language==Language::English || !*key)return key;
    std::wstring_view target(key);
    auto found=std::lower_bound(std::begin(strings),std::end(strings),target,
        [](const Row& row,std::wstring_view value){return row[0]<value;});
    if(found==std::end(strings)||target!=(*found)[0])return key;
    return (*found)[size_t(language)];
}
}
