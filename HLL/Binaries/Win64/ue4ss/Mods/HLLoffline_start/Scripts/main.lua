-- HLLoffline_start | 测试v0.1
local catalog = {
  {"400号高地","战争",{
    {"标准","level","/Game/Maps/hill400_warfare"},
    {"夜间","info",""},
  }},
  {"佛依","战争",{
    {"标准","level","/Game/Maps/foy_warfare"},
    {"夜间","level","/Game/Maps/foy_warfare_night"},
  }},
  {"卡朗唐","战争",{
    {"标准","level","/Game/Maps/carentan_warfare"},
    {"夜间","level","/Game/Maps/carentan_warfare_night"},
  }},
  {"哈尔科夫","战争",{
    {"标准","level","/Game/Maps/kharkov_warfare"},
    {"夜间","level","/Game/Maps/kharkov_warfare_night"},
  }},
  {"圣梅尔埃格利斯","战争",{
    {"标准","level","/Game/Maps/stmereeglise_warfare"},
    {"夜间","level","/Game/Maps/stmereeglise_warfare_night"},
  }},
  {"圣玛丽德蒙特","战争",{
    {"标准","level","/Game/Maps/stmariedumont_warfare"},
    {"夜间","level","/Game/Maps/stmariedumont_warfare_night"},
  }},
  {"奥马哈海滩","战争",{
    {"标准","level","/Game/Maps/omahabeach_warfare"},
    {"夜间","level","/Game/Maps/omahabeach_warfare_night"},
  }},
  {"库尔斯克","战争",{
    {"标准","level","/Game/Maps/kursk_warfare"},
    {"夜间","level","/Game/Maps/kursk_warfare_night"},
  }},
  {"德里尔","战争",{
    {"标准","level","/Game/Maps/driel_warfare"},
    {"夜间","level","/Game/Maps/driel_warfare_night"},
  }},
  {"斯大林格勒","战争",{
    {"标准","level","/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_Warfare"},
    {"夜间","level","/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_Warfare_Night"},
  }},
  {"犹他海滩","战争",{
    {"标准","level","/Game/Maps/utahbeach_warfare"},
    {"夜间","level","/Game/Maps/utahbeach_warfare_night"},
  }},
  {"紫心小道","战争",{
    {"标准","level","/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_Warfare"},
    {"夜间","level","/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_Warfare_Night"},
  }},
  {"许特根森林","战争",{
    {"标准","level","/Game/Maps/hurtgenforest_warfare_V2"},
    {"夜间","level","/Game/Maps/hurtgenforest_warfare_V2_night"},
  }},
  {"阿拉曼","战争",{
    {"标准","level","/Game/Maps/elalamein_warfare"},
    {"夜间","level","/Game/Maps/elalamein_warfare_night"},
  }},
  {"雷马根","战争",{
    {"标准","level","/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_Warfare"},
    {"夜间","level","/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_WarfareNight"},
  }},
  {"400号高地","进攻",{
    {"德军","level","/Game/Maps/hill400_offensive_ger"},
    {"美军","level","/Game/Maps/hill400_offensive_US"},
  }},
  {"佛依","进攻",{
    {"德军","level","/Game/Maps/foy_offensive_ger"},
    {"美军","level","/Game/Maps/foy_offensive_us"},
  }},
  {"卡朗唐","进攻",{
    {"德军","level","/Game/Maps/carentan_offensive_ger"},
    {"美军","level","/Game/Maps/carentan_offensive_us"},
  }},
  {"哈尔科夫","进攻",{
    {"德军","level","/Game/Maps/kharkov_offensive_ger"},
    {"苏军","level","/Game/Maps/kharkov_offensive_rus"},
  }},
  {"圣梅尔埃格利斯","进攻",{
    {"德军","level","/Game/Maps/stmereeglise_offensive_ger"},
    {"美军","level","/Game/Maps/stmereeglise_offensive_us"},
  }},
  {"圣玛丽德蒙特","进攻",{
    {"德军","level","/Game/Maps/stmariedumont_off_ger"},
    {"美军","level","/Game/Maps/stmariedumont_off_us"},
  }},
  {"奥马哈海滩","进攻",{
    {"德军","level","/Game/Maps/omahabeach_offensive_ger"},
    {"美军","level","/Game/Maps/omahabeach_offensive_us"},
  }},
  {"库尔斯克","进攻",{
    {"德军","level","/Game/Maps/kursk_offensive_ger"},
    {"苏军","level","/Game/Maps/kursk_offensive_rus"},
  }},
  {"德里尔","进攻",{
    {"德军","level","/Game/Maps/driel_offensive_ger"},
    {"美军","level","/Game/Maps/driel_offensive_us"},
  }},
  {"斯大林格勒","进攻",{
    {"德军","level","/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_OffensiveGER"},
    {"苏军","level","/Game/_BNW/Maps/RUS/STA_L_1942/STA_L_1942_OffensiveRUS"},
  }},
  {"犹他海滩","进攻",{
    {"德军","level","/Game/Maps/utahbeach_offensive_ger"},
    {"美军","level","/Game/Maps/utahbeach_offensive_us"},
  }},
  {"紫心小道","进攻",{
    {"德军","level","/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_OffensiveGER"},
    {"美军","level","/Game/_BNW/Maps/FRA/PHL_L_1944/PHL_L_1944_OffensiveUS"},
  }},
  {"许特根森林","进攻",{
    {"德军","level","/Game/Maps/hurtgenforest_offensive_ger"},
    {"美军","level","/Game/Maps/hurtgenforest_offensive_US"},
  }},
  {"阿拉曼","进攻",{
    {"德军","level","/Game/Maps/elalamein_offensive_ger"},
    {"英军","level","/Game/Maps/elalamein_offensive_CW"},
  }},
  {"雷马根","进攻",{
    {"德军","level","/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_OffensiveGER"},
    {"美军","level","/Game/_BNW/Maps/GER/REM_L_1945/REM_L_1945_OffensiveUS"},
  }},
  {"400号高地","遭遇战",{
    {"白天","level","/Game/_BNW/Maps/GER/HIL_S_1944/HIL_S_1944_Day_P_Skirmish"},
    {"黄昏","level","/Game/_BNW/Maps/GER/HIL_S_1944/HIL_S_1944_Dusk_P_Skirmish"},
    {"夜间","info",""},
  }},
  {"卡朗唐","遭遇战",{
    {"白天","level","/Game/_BNW/Maps/FRA/CAR_S_1944/CAR_S_1944_Day_P_Skirmish"},
    {"雨天","level","/Game/_BNW/Maps/FRA/CAR_S_1944/CAR_S_1944_Rain_P_Skirmish"},
    {"黄昏","level","/Game/_BNW/Maps/FRA/CAR_S_1944/CAR_S_1944_Dusk_P_Skirmish"},
  }},
  {"圣梅尔埃格利斯","遭遇战",{
    {"夜间","level","/Game/_BNW/Maps/FRA/SME_S_1944/SME_S_1944_Night_P_Skirmish"},
    {"清晨","level","/Game/_BNW/Maps/FRA/SME_S_1944/SME_S_1944_Morning_P_Skirmish"},
    {"白天","level","/Game/_BNW/Maps/FRA/SME_S_1944/SME_S_1944_Day_P_Skirmish"},
  }},
  {"圣玛丽德蒙特","遭遇战",{
    {"夜间","level","/Game/_BNW/Maps/FRA/SMDM_S_1944/SMDM_S_1944_Night_P_Skirmish"},
    {"白天","level","/Game/_BNW/Maps/FRA/SMDM_S_1944/SMDM_S_1944_Day_P_Skirmish"},
    {"雨天","level","/Game/_BNW/Maps/FRA/SMDM_S_1944/SMDM_S_1944_Rain_P_Skirmish"},
  }},
  {"德里尔","遭遇战",{
    {"标准","level","/Game/_BNW/Maps/NTL/DRL_S_1944/DRL_S_1944_P_Skirmish"},
    {"夜间","level","/Game/_BNW/Maps/NTL/DRL_S_1944/DRL_S_1944_Night_P_Skirmish"},
    {"白天","level","/Game/_BNW/Maps/NTL/DRL_S_1944/DRL_S_1944_Day_P_Skirmish"},
  }},
  {"斯大林格勒","遭遇战",{
    {"阴天","level","/Game/_BNW/Maps/RUS/STA_S_1942/STA_S_1942_P_Skirmish_Overcast"},
    {"黄昏","level","/Game/_BNW/Maps/RUS/STA_S_1942/STA_S_1942_P_Skirmish_Dusk"},
  }},
  {"紫心小道","遭遇战",{
    {"夜间","level","/Game/_BNW/Maps/FRA/PHL_S_1944/PHL_S_1944_Night_P_Skirmish"},
    {"清晨","level","/Game/_BNW/Maps/FRA/PHL_S_1944/PHL_S_1944_Morning_P_Skirmish"},
    {"雨天","level","/Game/_BNW/Maps/FRA/PHL_S_1944/PHL_S_1944_Rain_P_Skirmish"},
  }},
  {"阿拉曼","遭遇战",{
    {"标准","level","/Game/_BNW/Maps/EGY/ELA_S_1942/ELA_S_1942_P_Skirmish"},
    {"夜间","level","/Game/_BNW/Maps/EGY/ELA_S_1942/ELA_S_1942_Night_P_Skirmish"},
  }},
  {"雷马根","遭遇战",{
    {"夜间","level","/Game/_BNW/Maps/GER/REM_S_1945/REM_S_1945_P_Skirmish_Night"},
    {"白天","level","/Game/_BNW/Maps/GER/REM_S_1945/REM_S_1945_P_Skirmish_Day"},
  }},
  {"400号高地","征服",{
    {"白天","level","/Game/_BNW/Maps/GER/HIL_L_1944/HIL_L_1944_Conquest_Day"},
  }},
  {"卡朗唐","征服",{
    {"白天","level","/Game/_BNW/Maps/FRA/CAR_L_1944/CAR_L_Conquest/CAR_L_1944_Conquest_Day"},
  }},
  {"哈尔科夫","征服",{
    {"白天","level","/Game/_BNW/Maps/UA/KHA_L_1943/KHA_L_1943_Conquest_Day"},
  }},
  {"圣梅尔埃格利斯","征服",{
    {"白天","level","/Game/_BNW/Maps/FRA/SME_L_1944/SME_L_1944_Conquest_Day"},
  }},
  {"圣玛丽德蒙特","征服",{
    {"白天","level","/Game/_BNW/Maps/FRA/SMDM_L_1944/SMDM_L_1944_Conquest_Day"},
  }},
  {"奥马哈海滩","征服",{
    {"白天","level","/Game/_BNW/Maps/FRA/OMA_L_1944/OMA_L_1944_Conquest_Day"},
  }},
  {"犹他海滩","征服",{
    {"白天","level","/Game/_BNW/Maps/FRA/UTA_L_1944/UTA_L_1944_Conquest_Day"},
  }},
  {"巴拉顿湖","战争",{
    {"白天","info",""},
    {"黄昏","info",""},
    {"黎明","info",""},
  }},
  {"托布鲁克","战争",{
    {"清晨","info",""},
    {"白天","info",""},
    {"黄昏","info",""},
  }},
  {"斯摩棱斯克","战争",{
    {"夜间","info",""},
    {"白天","info",""},
    {"黄昏","info",""},
  }},
  {"朱诺海滩","战争",{
    {"夜间","info",""},
    {"清晨","info",""},
    {"白天","info",""},
  }},
  {"泽洛高地","战争",{
    {"夜间","info",""},
    {"白天","info",""},
    {"阴天","info",""},
  }},
  {"艾森伯恩岭","战争",{
    {"夜间","info",""},
    {"清晨","info",""},
    {"白天","info",""},
  }},
  {"莫尔坦","战争",{
    {"夜间","info",""},
    {"白天","info",""},
    {"阴天","info",""},
    {"黄昏","info",""},
  }},
  {"巴拉顿湖","进攻",{
    {"德军 · 白天","info",""},
    {"德军 · 黄昏","info",""},
    {"德军 · 黎明","info",""},
    {"苏军 · 白天","info",""},
    {"苏军 · 黄昏","info",""},
    {"苏军 · 黎明","info",""},
  }},
  {"托布鲁克","进攻",{
    {"德军 · 清晨","info",""},
    {"德军 · 白天","info",""},
    {"德军 · 黄昏","info",""},
    {"英军 · 清晨","info",""},
    {"英军 · 白天","info",""},
    {"英军 · 黄昏","info",""},
  }},
  {"斯摩棱斯克","进攻",{
    {"德军 · 夜间","info",""},
    {"德军 · 白天","info",""},
    {"德军 · 黄昏","info",""},
    {"苏军 · 夜间","info",""},
    {"苏军 · 白天","info",""},
    {"苏军 · 黄昏","info",""},
  }},
  {"朱诺海滩","进攻",{
    {"加军 · 夜间","info",""},
    {"加军 · 清晨","info",""},
    {"加军 · 白天","info",""},
    {"德军 · 夜间","info",""},
    {"德军 · 清晨","info",""},
    {"德军 · 白天","info",""},
  }},
  {"泽洛高地","进攻",{
    {"德军 · 夜间","info",""},
    {"德军 · 白天","info",""},
    {"德军 · 阴天","info",""},
    {"苏军 · 夜间","info",""},
    {"苏军 · 白天","info",""},
    {"苏军 · 阴天","info",""},
  }},
  {"艾森伯恩岭","进攻",{
    {"德军 · 夜间","info",""},
    {"德军 · 清晨","info",""},
    {"德军 · 白天","info",""},
    {"美军 · 夜间","info",""},
    {"美军 · 清晨","info",""},
    {"美军 · 白天","info",""},
  }},
  {"莫尔坦","进攻",{
    {"德军 · 夜间","info",""},
    {"德军 · 白天","info",""},
    {"德军 · 阴天","info",""},
    {"德军 · 黄昏","info",""},
    {"美军 · 夜间","info",""},
    {"美军 · 白天","info",""},
    {"美军 · 阴天","info",""},
    {"美军 · 黄昏","info",""},
  }},
  {"佛依","遭遇战",{
    {"标准","info",""},
  }},
  {"哈尔科夫","遭遇战",{
    {"标准","info",""},
  }},
  {"巴拉顿湖","遭遇战",{
    {"白天","info",""},
    {"黄昏","info",""},
    {"黎明","info",""},
  }},
  {"托布鲁克","遭遇战",{
    {"清晨","info",""},
    {"白天","info",""},
    {"黄昏","info",""},
  }},
  {"斯摩棱斯克","遭遇战",{
    {"夜间","info",""},
    {"白天","info",""},
    {"黄昏","info",""},
  }},
  {"朱诺海滩","遭遇战",{
    {"夜间","info",""},
    {"清晨","info",""},
    {"白天","info",""},
  }},
  {"艾森伯恩岭","遭遇战",{
    {"夜间","info",""},
    {"清晨","info",""},
    {"白天","info",""},
  }},
  {"莫尔坦","遭遇战",{
    {"夜间","info",""},
    {"白天","info",""},
    {"阴天","info",""},
    {"黄昏","info",""},
  }},
  {"佛依","征服",{
    {"标准","info",""},
  }},
  {"巴拉顿湖","征服",{
    {"白天","info",""},
    {"黄昏","info",""},
    {"黎明","info",""},
  }},
  {"库尔斯克","征服",{
    {"白天","info",""},
  }},
  {"德里尔","征服",{
    {"标准","info",""},
  }},
  {"托布鲁克","征服",{
    {"清晨","info",""},
    {"白天","info",""},
    {"黄昏","info",""},
  }},
  {"斯摩棱斯克","征服",{
    {"夜间","info",""},
    {"白天","info",""},
    {"黄昏","info",""},
  }},
  {"朱诺海滩","征服",{
    {"夜间","info",""},
    {"清晨","info",""},
    {"白天","info",""},
  }},
  {"艾森伯恩岭","征服",{
    {"夜间","info",""},
    {"清晨","info",""},
    {"白天","info",""},
  }},
  {"莫尔坦","征服",{
    {"白天","info",""},
    {"阴天","info",""},
    {"黄昏","info",""},
  }},
  {"布雷库尔庄园","目标战",{
    {"标准","info",""},
    {"傍晚","info",""},
    {"夜间","info",""},
  }},
}
-- Native local browser. Keep the server session subsystem out of local travel.
local function log(x) print("[HLLoffline_start] "..tostring(x).."\n") end
local function valid(o) return o and o:IsValid() end
-- Presentation only: keep canonical routing, loading rules and historical variants intact.
local enlistI18n={
  lang="zh-CN",
  iniDir=nil,
  maps={
    ["zh-CN"]={
      ["400号高地"]="400号高地",["佛依"]="佛依",["卡朗唐"]="卡朗唐",["哈尔科夫"]="哈尔科夫",
      ["圣梅尔埃格利斯"]="圣梅尔埃格利斯",["圣玛丽德蒙特"]="圣玛丽德蒙特",["奥马哈海滩"]="奥马哈海滩",["库尔斯克"]="库尔斯克",
      ["德里尔"]="德里尔",["斯大林格勒"]="斯大林格勒",["犹他海滩"]="犹他海滩",["紫心小道"]="紫心小道",
      ["许特根森林"]="许特根森林",["阿拉曼"]="阿拉曼",["雷马根"]="雷马根",["巴拉顿湖"]="巴拉顿湖",
      ["托布鲁克"]="托布鲁克",["斯摩棱斯克"]="斯摩棱斯克",["朱诺海滩"]="朱诺海滩",["泽洛高地"]="泽洛高地",
      ["艾森伯恩岭"]="艾森伯恩岭",["莫尔坦"]="莫尔坦",["布雷库尔庄园"]="布雷库尔庄园",
    },
    ["zh-TW"]={
      ["400号高地"]="400號高地",["佛依"]="佛依",["卡朗唐"]="卡朗唐",["哈尔科夫"]="哈爾科夫",
      ["圣梅尔埃格利斯"]="聖梅爾埃格利斯",["圣玛丽德蒙特"]="聖瑪麗德蒙特",["奥马哈海滩"]="奧馬哈海灘",["库尔斯克"]="庫爾斯克",
      ["德里尔"]="德里爾",["斯大林格勒"]="史達林格勒",["犹他海滩"]="猶他海灘",["紫心小道"]="紫心小道",
      ["许特根森林"]="許特根森林",["阿拉曼"]="阿拉曼",["雷马根"]="雷馬根",["巴拉顿湖"]="巴拉頓湖",
      ["托布鲁克"]="托布魯克",["斯摩棱斯克"]="斯摩稜斯克",["朱诺海滩"]="朱諾海灘",["泽洛高地"]="澤洛高地",
      ["艾森伯恩岭"]="艾森伯恩嶺",["莫尔坦"]="莫爾坦",["布雷库尔庄园"]="布雷庫爾莊園",
    },
    ["en"]={
      ["400号高地"]="Hill 400",["佛依"]="Foy",["卡朗唐"]="Carentan",["哈尔科夫"]="Kharkov",
      ["圣梅尔埃格利斯"]="Sainte-Mère-Église",["圣玛丽德蒙特"]="Sainte-Marie-du-Mont",["奥马哈海滩"]="Omaha Beach",["库尔斯克"]="Kursk",
      ["德里尔"]="Driel",["斯大林格勒"]="Stalingrad",["犹他海滩"]="Utah Beach",["紫心小道"]="Purple Heart Lane",
      ["许特根森林"]="Hürtgen Forest",["阿拉曼"]="El Alamein",["雷马根"]="Remagen",["巴拉顿湖"]="Lake Balaton",
      ["托布鲁克"]="Tobruk",["斯摩棱斯克"]="Smolensk",["朱诺海滩"]="Juno Beach",["泽洛高地"]="Seelow Heights",
      ["艾森伯恩岭"]="Elsenborn Ridge",["莫尔坦"]="Mortain",["布雷库尔庄园"]="Brécourt Manor",
    },
    ["ja"]={
      ["400号高地"]="ヒル400",["佛依"]="フォワ",["卡朗唐"]="カランタン",["哈尔科夫"]="ハリコフ",
      ["圣梅尔埃格利斯"]="サント＝メール＝エグリーズ",["圣玛丽德蒙特"]="サント＝マリー＝デュ＝モン",["奥马哈海滩"]="オマハ・ビーチ",["库尔斯克"]="クルスク",
      ["德里尔"]="ドリール",["斯大林格勒"]="スターリングラード",["犹他海滩"]="ユタ・ビーチ",["紫心小道"]="パープルハート・レーン",
      ["许特根森林"]="ヒュルトゲンの森",["阿拉曼"]="エル・アラメイン",["雷马根"]="レマーゲン",["巴拉顿湖"]="バラトン湖",
      ["托布鲁克"]="トブルク",["斯摩棱斯克"]="スモレンスク",["朱诺海滩"]="ジュノー・ビーチ",["泽洛高地"]="ゼーロウ高地",
      ["艾森伯恩岭"]="エルゼンボルン尾根",["莫尔坦"]="モルタン",["布雷库尔庄园"]="ブレクール庄園",
    },
    ["ko"]={
      ["400号高地"]="400고지",["佛依"]="푸아",["卡朗唐"]="카랑탕",["哈尔科夫"]="하르키우",
      ["圣梅尔埃格利斯"]="생트메르에글리즈",["圣玛丽德蒙特"]="생트마리뒤몽",["奥马哈海滩"]="오마하 해변",["库尔斯克"]="쿠르스크",
      ["德里尔"]="드릴",["斯大林格勒"]="스탈린그라드",["犹他海滩"]="유타 해변",["紫心小道"]="퍼플 하트 레인",
      ["许特根森林"]="휘르트겐 숲",["阿拉曼"]="엘 알라메인",["雷马根"]="레마겐",["巴拉顿湖"]="벌러톤 호수",
      ["托布鲁克"]="토브룩",["斯摩棱斯克"]="스몰렌스크",["朱诺海滩"]="주노 해변",["泽洛高地"]="젤로 고지",
      ["艾森伯恩岭"]="엘젠보른 능선",["莫尔坦"]="모르탱",["布雷库尔庄园"]="브레쿠르 저택",
    },
    ["de"]={
      ["400号高地"]="Hügel 400",["佛依"]="Foy",["卡朗唐"]="Carentan",["哈尔科夫"]="Charkow",
      ["圣梅尔埃格利斯"]="Sainte-Mère-Église",["圣玛丽德蒙特"]="Sainte-Marie-du-Mont",["奥马哈海滩"]="Omaha Beach",["库尔斯克"]="Kursk",
      ["德里尔"]="Driel",["斯大林格勒"]="Stalingrad",["犹他海滩"]="Utah Beach",["紫心小道"]="Purple Heart Lane",
      ["许特根森林"]="Hürtgenwald",["阿拉曼"]="El Alamein",["雷马根"]="Remagen",["巴拉顿湖"]="Plattensee",
      ["托布鲁克"]="Tobruk",["斯摩棱斯克"]="Smolensk",["朱诺海滩"]="Juno Beach",["泽洛高地"]="Seelower Höhen",
      ["艾森伯恩岭"]="Elsenborn-Rücken",["莫尔坦"]="Mortain",["布雷库尔庄园"]="Gutshof Brécourt",
    },
    ["fr"]={
      ["400号高地"]="Cote 400",["佛依"]="Foy",["卡朗唐"]="Carentan",["哈尔科夫"]="Kharkov",
      ["圣梅尔埃格利斯"]="Sainte-Mère-Église",["圣玛丽德蒙特"]="Sainte-Marie-du-Mont",["奥马哈海滩"]="Omaha Beach",["库尔斯克"]="Koursk",
      ["德里尔"]="Driel",["斯大林格勒"]="Stalingrad",["犹他海滩"]="Utah Beach",["紫心小道"]="Purple Heart Lane",
      ["许特根森林"]="Forêt de Hürtgen",["阿拉曼"]="El Alamein",["雷马根"]="Remagen",["巴拉顿湖"]="Lac Balaton",
      ["托布鲁克"]="Tobrouk",["斯摩棱斯克"]="Smolensk",["朱诺海滩"]="Juno Beach",["泽洛高地"]="Hauteurs de Seelow",
      ["艾森伯恩岭"]="Crête d'Elsenborn",["莫尔坦"]="Mortain",["布雷库尔庄园"]="Manoir de Brécourt",
    },
    ["ru"]={
      ["400号高地"]="Высота 400",["佛依"]="Фой",["卡朗唐"]="Карантан",["哈尔科夫"]="Харьков",
      ["圣梅尔埃格利斯"]="Сент-Мер-Эглиз",["圣玛丽德蒙特"]="Сент-Мари-дю-Мон",["奥马哈海滩"]="Омаха-Бич",["库尔斯克"]="Курск",
      ["德里尔"]="Дрил",["斯大林格勒"]="Сталинград",["犹他海滩"]="Юта-Бич",["紫心小道"]="Дорога Пурпурного сердца",
      ["许特根森林"]="Хюртгенский лес",["阿拉曼"]="Эль-Аламейн",["雷马根"]="Ремаген",["巴拉顿湖"]="Озеро Балатон",
      ["托布鲁克"]="Тобрук",["斯摩棱斯克"]="Смоленск",["朱诺海滩"]="Джуно-Бич",["泽洛高地"]="Зееловские высоты",
      ["艾森伯恩岭"]="Хребет Эльзенборн",["莫尔坦"]="Мортен",["布雷库尔庄园"]="Поместье Брекур",
    },
  },
  modes={
    ["zh-CN"]={["战争"]="冲突模式",["进攻"]="进攻模式",["遭遇战"]="遭遇战",["征服"]="征服模式",["目标战"]="遭遇战"},
    ["zh-TW"]={["战争"]="衝突模式",["进攻"]="進攻模式",["遭遇战"]="遭遇戰",["征服"]="征服模式",["目标战"]="遭遇戰"},
    ["en"]={["战争"]="Warfare",["进攻"]="Offensive",["遭遇战"]="Skirmish",["征服"]="Control",["目标战"]="Skirmish"},
    ["ja"]={["战争"]="ウォーフェア",["进攻"]="オフェンシブ",["遭遇战"]="スカーミッシュ",["征服"]="コントロール",["目标战"]="スカーミッシュ"},
    ["ko"]={["战争"]="워페어",["进攻"]="오펜시브",["遭遇战"]="스커미시",["征服"]="컨트롤",["目标战"]="스커미시"},
    ["de"]={["战争"]="Kriegsführung",["进攻"]="Offensive",["遭遇战"]="Scharmützel",["征服"]="Kontrolle",["目标战"]="Scharmützel"},
    ["fr"]={["战争"]="Guerre",["进攻"]="Offensive",["遭遇战"]="Escarmouche",["征服"]="Contrôle",["目标战"]="Escarmouche"},
    ["ru"]={["战争"]="Война",["进攻"]="Наступление",["遭遇战"]="Схватка",["征服"]="Контроль",["目标战"]="Схватка"},
  },
  vars={
    ["zh-CN"]={["标准"]="标准",["夜间"]="夜间",["白天"]="白天",["黄昏"]="黄昏",["清晨"]="清晨",["雨天"]="雨天",["阴天"]="阴天",["黎明"]="黎明",["傍晚"]="傍晚",["德军"]="德军",["美军"]="美军",["苏军"]="苏军",["英军"]="英军",["加军"]="加军"},
    ["zh-TW"]={["标准"]="標準",["夜间"]="夜間",["白天"]="白天",["黄昏"]="黃昏",["清晨"]="清晨",["雨天"]="雨天",["阴天"]="陰天",["黎明"]="黎明",["傍晚"]="傍晚",["德军"]="德軍",["美军"]="美軍",["苏军"]="蘇軍",["英军"]="英軍",["加军"]="加軍"},
    ["en"]={["标准"]="Standard",["夜间"]="Night",["白天"]="Day",["黄昏"]="Dusk",["清晨"]="Morning",["雨天"]="Rain",["阴天"]="Overcast",["黎明"]="Dawn",["傍晚"]="Evening",["德军"]="GER",["美军"]="US",["苏军"]="USSR",["英军"]="UK",["加军"]="CAN"},
    ["ja"]={["标准"]="標準",["夜间"]="夜間",["白天"]="昼間",["黄昏"]="夕暮れ",["清晨"]="早朝",["雨天"]="雨天",["阴天"]="曇天",["黎明"]="夜明け",["傍晚"]="夕方",["德军"]="ドイツ軍",["美军"]="アメリカ軍",["苏军"]="ソ連軍",["英军"]="イギリス軍",["加军"]="カナダ軍"},
    ["ko"]={["标准"]="표준",["夜间"]="야간",["白天"]="주간",["黄昏"]="황혼",["清晨"]="새벽",["雨天"]="우천",["阴天"]="흐림",["黎明"]="여명",["傍晚"]="저녁",["德军"]="독일군",["美军"]="미군",["苏军"]="소련군",["英军"]="영국군",["加军"]="캐나다군"},
    ["de"]={["标准"]="Standard",["夜间"]="Nacht",["白天"]="Tag",["黄昏"]="Dämmerung",["清晨"]="Morgen",["雨天"]="Regen",["阴天"]="Bewölkt",["黎明"]="Morgengrauen",["傍晚"]="Abend",["德军"]="DE",["美军"]="US",["苏军"]="UdSSR",["英军"]="GB",["加军"]="KAN"},
    ["fr"]={["标准"]="Standard",["夜间"]="Nuit",["白天"]="Jour",["黄昏"]="Crépuscule",["清晨"]="Matin",["雨天"]="Pluie",["阴天"]="Couvert",["黎明"]="Aube",["傍晚"]="Soir",["德军"]="ALL",["美军"]="US",["苏军"]="URSS",["英军"]="RU",["加军"]="CAN"},
    ["ru"]={["标准"]="Стандарт",["夜间"]="Ночь",["白天"]="День",["黄昏"]="Сумерки",["清晨"]="Утро",["雨天"]="Дождь",["阴天"]="Пасмурно",["黎明"]="Рассвет",["傍晚"]="Вечер",["德军"]="Герм.",["美军"]="США",["苏军"]="СССР",["英军"]="Брит.",["加军"]="Кан."},
  },
  ui={
    ["zh-CN"]={page="招募",joinTip="进入所选本地地图和模式",joinBtn="加入服务器",catOnly="仅目录",locTag="本地",noEntry="无独立入口",cycle="再点该行切换",srvFmt="本地服务器   %d   ·   离线单机",flt="本地",stillMenu="仍在菜单，加载未确认",openFail="未能打开所选入口，请重新选择"},
    ["zh-TW"]={page="招募",joinTip="進入所選本地地圖與模式",joinBtn="加入伺服器",catOnly="僅目錄",locTag="本地",noEntry="無獨立入口",cycle="再點該行切換",srvFmt="本地伺服器   %d   ·   離線單機",flt="本地",stillMenu="仍在選單，載入未確認",openFail="未能開啟所選入口，請重新選擇"},
    ["en"]={page="ENLIST",joinTip="Launch selected offline map and mode",joinBtn="JOIN SERVER",catOnly="Catalog Only",locTag="Local",noEntry="No Standalone Entry",cycle="Click row again to switch",srvFmt="LOCAL SERVERS   %d   ·   Offline Solo",flt="Local",stillMenu="Still in menu; level load not confirmed",openFail="Failed to open selected entry; please pick another"},
    ["ja"]={page="入隊",joinTip="選択したオフラインマップとモードを開始",joinBtn="サーバー参加",catOnly="カタログのみ",locTag="ローカル",noEntry="単独起動不可",cycle="再クリックで切替",srvFmt="ローカルサーバー   %d   ·   オフライン",flt="ローカル",stillMenu="メニューのままです（読込未確認）",openFail="選択項目を開けませんでした。再選択してください"},
    ["ko"]={page="참전",joinTip="선택한 오프라인 맵과 모드 시작",joinBtn="서버 참가",catOnly="목록 전용",locTag="로컬",noEntry="단독 진입 불가",cycle="행 다시 클릭하여 전환",srvFmt="로컬 서버   %d   ·   오프라인 솔로",flt="로컬",stillMenu="메뉴에 머물러 있음 (로드 미확인)",openFail="선택한 항목을 열지 못했습니다. 다시 선택하세요"},
    ["de"]={page="EINBERUFUNG",joinTip="Gewählte Offline-Karte und Modus starten",joinBtn="SERVER BEITRETEN",catOnly="Nur Katalog",locTag="Lokal",noEntry="Kein eigener Start",cycle="Erneut klicken zum Wechseln",srvFmt="LOKALE SERVER   %d   ·   Offline-Solo",flt="Lokal",stillMenu="Noch im Menü; Laden nicht bestätigt",openFail="Eintrag konnte nicht geöffnet werden, bitte neu wählen"},
    ["fr"]={page="S'ENGAGER",joinTip="Lancer la carte et le mode hors-ligne sélectionnés",joinBtn="REJOINDRE",catOnly="Catalogue seul",locTag="Local",noEntry="Pas d'entrée dédiée",cycle="Recliquer pour changer",srvFmt="SERVEURS LOCAUX   %d   ·   Solo hors-ligne",flt="Local",stillMenu="Toujours au menu ; chargement non confirmé",openFail="Impossible d'ouvrir l'entrée, veuillez en choisir une autre"},
    ["ru"]={page="ВЕРБОВКА",joinTip="Запустить выбранную офлайн-карту и режим",joinBtn="ВОЙТИ НА СЕРВЕР",catOnly="Только каталог",locTag="Локально",noEntry="Нет отдельного входа",cycle="Нажмите ещё раз для смены",srvFmt="ЛОКАЛЬНЫЕ СЕРВЕРЫ   %d   ·   Офлайн",flt="Локально",stillMenu="Всё ещё в меню; загрузка не подтверждена",openFail="Не удалось открыть выбранную карту, выберите другую"},
  },
}
local botFixDirCache
local botFixSearchDirs
local function getBotFixSearchDirs()
    if botFixSearchDirs then return botFixSearchDirs end
    local list={"ue4ss/Mods/HLLBotFix/","HLL/Binaries/Win64/ue4ss/Mods/HLLBotFix/","Mods/HLLBotFix/"}
    if debug and debug.getinfo then
        local okSrc,src=pcall(function() return debug.getinfo(1,"S").source end)
        if okSrc and type(src)=="string" and src:sub(1,1)=="@" then
            local norm=src:sub(2):gsub("\\","/")
            local modsDir=norm:match("^(.*/[Mm]ods)/[^/]+/[Ss]cripts/[^/]+$")
            if modsDir then
                local cand=modsDir.."/HLLBotFix/"
                local dup=false
                for _,d in ipairs(list) do if d==cand then dup=true;break end end
                if not dup then list[#list+1]=cand end
            end
        end
    end
    botFixSearchDirs=list
    return list
end
local function findBotFixDir()
    if botFixDirCache then return botFixDirCache end
    if not io or not io.open then return nil end
    for _,probe in ipairs({"solo.ini","vehicles.tsv","bays.tsv"}) do
        for _,d in ipairs(getBotFixSearchDirs()) do
            local f=io.open(d..probe,"r")
            if f then f:close();botFixDirCache=d;return d end
        end
    end
end
local function botFixFileCandidates(name)
    local out,seen={},{}
    local cached=findBotFixDir()
    if cached then out[1]=cached..name;seen[out[1]]=true end
    for _,d in ipairs(getBotFixSearchDirs()) do
        local p=d..name
        if not seen[p] then out[#out+1]=p;seen[p]=true end
    end
    return out
end
local function syncEnlistLang()
    if not (io and io.open) then return enlistI18n.lang end
    if not enlistI18n.iniDir then
        enlistI18n.iniDir=findBotFixDir()
    end
    if enlistI18n.iniDir then
        local f=io.open(enlistI18n.iniDir.."solo.ini","r")
        if f then
            for line in f:lines() do
                local v=line:match("^Lang=([%w%-]+)")
                if v and enlistI18n.ui[v] then enlistI18n.lang=v;break end
            end
            f:close()
        end
    end
    return enlistI18n.lang
end
local function uiText(key)
    local t=enlistI18n.ui[enlistI18n.lang] or enlistI18n.ui["zh-CN"]
    return t[key] or enlistI18n.ui["zh-CN"][key] or key
end
local function displayMap(name)
    local t=enlistI18n.maps[enlistI18n.lang] or enlistI18n.maps["zh-CN"]
    return t[name] or name
end
local function displayMode(row)
    local t=enlistI18n.modes[enlistI18n.lang] or enlistI18n.modes["zh-CN"]
    return t[row[2]] or row[2]
end
local function displayVariant(v)
    local t=enlistI18n.vars[enlistI18n.lang] or enlistI18n.vars["zh-CN"]
    if t[v] then return t[v] end
    local a,b=v:match("^(.-)%s*·%s*(.+)$")
    if a and b then return (t[a] or a).." · "..(t[b] or b) end
    return v
end
local function label(r) return displayMap(r[1]).." - "..displayMode(r) end
local function str(v) if type(v)=="string" then return v end; return v:ToString() end
local function txt(w,t) if valid(w) then w:SetText(FText(t)) end end
local function hide(w) if valid(w) then w:SetVisibility(1) end end
local function disable(w) if valid(w) then w:SetIsEnabled(false) end end
local function rgba(r,g,b,a) return {R=r,G=g,B=b,A=a or 1} end
local white=rgba(1,1,1)
local gold=rgba(1,.77,.17)
local state,session
local errors={}
local function report(e)
    local k=tostring(e)
    if not errors[k] then errors[k]=true;log(k) end
end
local function safe(f,...)
    local ok,err=pcall(f,...)
    if not ok then report(err) end
    return ok
end
local function appendBotFixLog(s)
    log(s)
    if not io or not io.open then return end
    local d=findBotFixDir()
    if not d then return end
    pcall(function()
        local f=io.open(d.."HLLBotFix.log","a")
        if f then
            local ts=(os and os.date) and os.date("%Y-%m-%d %H:%M:%S.000") or "0000-00-00 00:00:00.000"
            f:write("["..ts.."] [HLLBotFix] "..tostring(s).."\n")
            f:close()
        end
    end)
end
_G.__HLL_MOD_LOG=appendBotFixLog
local ModHost=nil
do
    local okM,mh=pcall(function()
        local src=debug and debug.getinfo and debug.getinfo(1,"S") and debug.getinfo(1,"S").source or ""
        local dir=src:match("^@?(.*[/\\])[^/\\]+$")
        if dir then return dofile(dir.."mod_host.lua") end
        local d=findBotFixDir()
        if d then
            local p=d:gsub("HLLBotFix[/\\]?$","HLLoffline_start\\Scripts\\mod_host.lua")
            return dofile(p)
        end
    end)
    if okM and type(mh)=="table" then
        ModHost=mh
    else
        appendBotFixLog("[MOD-HOST] WARN: failed to load mod_host.lua: "..tostring(mh))
    end
end
local abilityAssetsIndexed=false
local abilityAssetsCatalog={}
local function readSoloFactionOptsFresh()
    local f1,f2=0,0
    if io and io.open then
        local d=findBotFixDir()
        local f=d and io.open(d.."solo.ini","r") or nil
        if f then
            for line in f:lines() do
                local v1=line:match("^%s*FactionTeam1%s*=%s*(%d+)")
                if v1 then f1=math.max(0,math.min(6,math.floor(tonumber(v1) or 0))) end
                local v2=line:match("^%s*FactionTeam2%s*=%s*(%d+)")
                if v2 then f2=math.max(0,math.min(6,math.floor(tonumber(v2) or 0))) end
            end
            f:close()
        end
    end
    return f1,f2
end
local function classifyAbilityPathLua(path)
    local low=tostring(path or ""):lower()
    if low=="" then return -1 end
    local function hasTok(tok)
        return low:find("[^%w]"..tok.."[^%w]")~=nil or low:match("^"..tok.."[^%w]")~=nil or low:match("[^%w]"..tok.."$")~=nil
    end
    local isDesert=(low:find("desert",1,true) or low:find("_na",1,true) or low:find("elalamein",1,true)
        or low:find("tobruk",1,true) or low:find("tob_",1,true) or low:find("africa",1,true) or low:find("dak",1,true)
        or low:find("8th",1,true) or low:find("eighth",1,true))~=nil
    if low:find("dak",1,true) or low:find("afrikakorps",1,true)
        or (isDesert and (hasTok("ger") or low:find("germany",1,true) or hasTok("axis"))) then
        return 4
    end
    if low:find("8th",1,true) or low:find("eighth",1,true) or hasTok("b8a")
        or (isDesert and (hasTok("gb") or hasTok("uk") or hasTok("com") or low:find("brit",1,true) or low:find("allies",1,true))) then
        return 5
    end
    if low:find("soviet",1,true) or low:find("russia",1,true) or low:find("ussr",1,true)
        or hasTok("rus") or hasTok("ru") or hasTok("sov")
        or ((low:find("kursk",1,true) or low:find("stalingrad",1,true) or low:find("kharkov",1,true)
            or low:find("smolensk",1,true) or low:find("smo_",1,true)
            or low:find("seelow",1,true) or low:find("see_",1,true)
            or low:find("balaton",1,true) or low:find("blt_",1,true) or low:find("bal_",1,true)) and low:find("allies",1,true)) then
        return 2
    end
    if low:find("commonwealth",1,true) or low:find("british",1,true) or low:find("britain",1,true)
        or hasTok("gb") or hasTok("uk") or hasTok("com") or hasTok("brit") or low:find("canadian",1,true)
        or ((low:find("driel",1,true) or low:find("juno",1,true) or low:find("jun_",1,true)) and low:find("allies",1,true)) then
        return isDesert and 5 or 3
    end
    if low:find("unitedstates",1,true) or low:find("american",1,true) or hasTok("usa") or hasTok("us") or low:find("allies_us",1,true) then
        return 1
    end
    if low:find("germany",1,true) or low:find("german",1,true) or low:find("wehrmacht",1,true) or hasTok("ger") or low:find("axis_ger",1,true) then
        return isDesert and 4 or 0
    end
    return -1
end
local function indexAndPreloadCustomFactionAbilities(targetMap)
    local d=findBotFixDir()
    if not abilityAssetsIndexed then
        local list,seen={},{}
        local function addEntry(pkg,an)
            if not pkg or pkg=="" or not an or an=="" then return end
            local full=pkg.."."..an
            if not seen[full] then
                seen[full]=true
                list[#list+1]=full
            end
        end
        pcall(function()
            local reg=StaticFindObject("/Script/AssetRegistry.Default__AssetRegistryHelpers")
            local registry=(reg and reg:IsValid()) and reg:GetAssetRegistry() or nil
            local foldersToScan,folderSeen={},{}
            local function addFolder(fp)
                if type(fp)=="string" and fp:sub(1,6)=="/Game/" and not folderSeen[fp] then
                    folderSeen[fp]=true
                    foldersToScan[#foldersToScan+1]=fp
                end
            end
            -- Step 1: Inspect any already-loaded UHLLMapAbilityData objects via FindAllOf to learn their exact cooked parent folder!
            local loadedAbs=FindAllOf("HLLMapAbilityData")
            if type(loadedAbs)=="table" then
                for _,ab in ipairs(loadedAbs) do
                    if ab and ab:IsValid() then
                        local fn=pcall(function() return ab:GetFullName() end) and ab:GetFullName() or ""
                        local pkg,an=fn:match("(/Game/[%w_/%-]+)%.([%w_%-]+)$")
                        if pkg and an then
                            addEntry(pkg,an)
                            local parent=pkg:match("^(.+)/[^/]+$")
                            if parent then
                                addFolder(parent)
                                local grand=parent:match("^(.+)/[^/]+$")
                                if grand and grand~="/Game" then addFolder(grand) end
                            end
                        end
                    end
                end
            end
            -- Step 2: Query AssetRegistry across discovered folders + common HLL gameplay/ability roots
            if registry and registry:IsValid() then
                local rows={}
                pcall(function() registry:GetAssetsByClass(FName("HLLMapAbilityData",1),rows,true) end)
                for i=1,(type(rows)=="table" and #rows or 0) do
                    local v=rows[i]
                    local pk=pcall(function() return v.PackageName:ToString() end) and v.PackageName:ToString() or nil
                    local an=pcall(function() return v.AssetName:ToString() end) and v.AssetName:ToString() or nil
                    addEntry(pk,an)
                end
                for _,fp in ipairs({
                    "/Game/Blueprints/Abilities","/Game/Blueprints/Commander","/Game/Blueprints/Meta",
                    "/Game/Blueprints/Data","/Game/Blueprints/DataTables","/Game/Blueprints/Gameplay",
                    "/Game/Blueprints/GameModes","/Game/Blueprints/Factions","/Game/Blueprints/Teams",
                    "/Game/Blueprints/Maps","/Game/Gameplay","/Game/Data","/Game/Abilities",
                    "/Game/Commander","/Game/Meta","/Game/DataTables","/Game/Factions","/Game/Teams"
                }) do
                    addFolder(fp)
                end
                for _,folder in ipairs(foldersToScan) do
                    local r2={}
                    pcall(function() registry:GetAssetsByPath(FName(folder,1),r2,true,false) end)
                    for i=1,(type(r2)=="table" and #r2 or 0) do
                        local v=r2[i]
                        local cls=pcall(function() return v.AssetClass:ToString() end) and v.AssetClass:ToString() or ""
                        local pk=pcall(function() return v.PackageName:ToString() end) and v.PackageName:ToString() or nil
                        local an=pcall(function() return v.AssetName:ToString() end) and v.AssetName:ToString() or nil
                        if cls=="HLLMapAbilityData" or (an and an:lower():find("defaultabilities",1,true)) or (an and an:lower():find("abilitydata",1,true)) then
                            addEntry(pk,an)
                        end
                    end
                end
            end
        end)
        if #list>0 then
            abilityAssetsIndexed=true
            abilityAssetsCatalog=list
            if d and io and io.open then
                pcall(function()
                    local tmp=d.."ability_assets.tsv.tmp"
                    local dst=d.."ability_assets.tsv"
                    local f=io.open(tmp,"w")
                    if f then
                        for _,p in ipairs(list) do
                            f:write(p.."\n")
                        end
                        f:close()
                        if os and os.remove then pcall(os.remove,dst) end
                        if os and os.rename then pcall(os.rename,tmp,dst) end
                    end
                end)
            end
            appendBotFixLog(("[HLLFaction] Indexed UHLLMapAbilityData assets=%d"):format(#list))
        end
    end
    local f1,f2=readSoloFactionOptsFresh()
    if (f1>0 or f2>0) and #abilityAssetsCatalog>0 and LoadAsset then
        local wantFacs={}
        if f1>0 then wantFacs[f1-1]=true end
        if f2>0 then wantFacs[f2-1]=true end
        -- Include base factions for desert variants (DAK->GER, B8A->COM)
        if wantFacs[4] then wantFacs[0]=true end
        if wantFacs[5] then wantFacs[3]=true end
        local mapLow=tostring(targetMap or ""):lower()
        local wantSkm=(mapLow:find("skirmish",1,true)~=nil or mapLow:find("_skm",1,true)~=nil)
        local loadedCnt=0
        for _,objPath in ipairs(abilityAssetsCatalog) do
            local fac=classifyAbilityPathLua(objPath)
            local low=objPath:lower()
            local isSkm=(low:find("skirmish",1,true)~=nil or low:find("_skm",1,true)~=nil)
            if wantFacs[fac] and (isSkm==wantSkm or not isSkm) and not low:find("test",1,true) then
                local okL=pcall(function() LoadAsset(objPath) end)
                if okL then loadedCnt=loadedCnt+1 end
            end
        end
        if loadedCnt>0 then
            appendBotFixLog(("[HLLFaction] Preloaded %d custom UHLLMapAbilityData asset(s) before StartListenServer (f1=%d f2=%d)"):format(
                loadedCnt,f1,f2))
        end
    end
end
local function setLeavingFlag(on)
    if not io or not io.open then return end
    local paths=botFixFileCandidates("leaving_match.flag")
    if on then
        for _,p in ipairs(paths) do
            local wrote=false
            pcall(function()
                local f=io.open(p,"w")
                if f then
                    f:write("leaving\n")
                    f:flush()
                    f:close()
                    wrote=true
                end
            end)
            if wrote then break end
        end
    else
        if os and os.remove then
            for _,p in ipairs(paths) do pcall(os.remove,p) end
        end
    end
end
local autoTestArmed=false
local autoTestSeenSince=nil
local lanJoinArmed=false
local lanJoinSeenSince=nil
local pveAutoHostArmed=false
local lanIniCache={at=-99,multi=false,pve=false,maxPlayers=16,forceSameTeam=1,humanTeam=0,port=7777}
local function readLanIniFlags()
    local clk=(os and os.clock) and os.clock() or 0
    if clk-lanIniCache.at<1.0 then return lanIniCache end
    lanIniCache.at=clk
    local lanEn,pveEn,maxP,forceSame,hTeam,port=0,0,16,1,0,7777
    pcall(function()
        if os and os.getenv and os.getenv("HLL_PVE_SERVER")=="1" then pveEn=1;lanEn=1 end
    end)
    if io and io.open then
        local d=findBotFixDir()
        if d then
            local f=io.open(d.."solo.ini","r")
            if f then
                for line in f:lines() do
                    local k,v=line:match("^([%a][%w_]*)=(%d+)")
                    if k=="LanEnabled" then lanEn=(tonumber(v)~=0) and 1 or 0
                    elseif k=="PvEServerMode" then pveEn=(tonumber(v)~=0) and 1 or 0
                    elseif k=="LanMaxPlayers" then maxP=math.max(2,math.min(32,tonumber(v) or 16))
                    elseif k=="LanForceSameTeam" then forceSame=(tonumber(v)~=0) and 1 or 0
                    elseif k=="LanHumanTeam" then hTeam=math.max(0,math.min(2,tonumber(v) or 0))
                    elseif k=="LanPort" then port=math.max(1024,math.min(65535,tonumber(v) or 7777)) end
                end
                f:close()
            end
        end
    end
    lanIniCache.multi=(lanEn==1 or pveEn==1)
    lanIniCache.pve=(pveEn==1)
    lanIniCache.maxPlayers=maxP
    lanIniCache.forceSameTeam=forceSame
    lanIniCache.humanTeam=hTeam
    lanIniCache.port=port
    return lanIniCache
end
local quickLaunchSeenSince=nil
local quickLaunchArmed=false
local autoTestEnv=false
pcall(function() autoTestEnv=(os and os.getenv and os.getenv("HLL_AUTOTEST")=="1")==true end)
local teardownUnits
local function gs() return StaticFindObject("/Script/Engine.Default__GameplayStatics") end
local function level(gi)
    return str(gs():GetCurrentLevelName(gi,true)):match("([^/]+)$"):lower()
end
-- Only a launch made here can arm the return action; never use an old world pointer.
local function track()
    local x=session
    if not x then return end
    if not valid(x.gi) then
        if teardownUnits then pcall(teardownUnits,x,true) end
        session=nil;return
    end
    if x.travelPending then return end
    if x.travelStartedAt and os and os.clock and (os.clock()-x.travelStartedAt)<2.0 then return end
    local now=level(x.gi)
    if now==x.home then
        if x.active then
            log("Returned to menu: "..now)
            if teardownUnits then pcall(teardownUnits,x,true) end
            if state then state.busy=false;state.fromReturn=true;state.pressed=nil end
            autoTestArmed=false;autoTestSeenSince=nil
            quickLaunchArmed=false;quickLaunchSeenSince=nil
            session=nil
        end
        return
    end
    if x.active and x.active~=now then
        if teardownUnits then pcall(teardownUnits,x,true) end
        session=nil;return
    end
    if not x.active and now~="" and now~="none" and not now:find("transition",1,true)
        and (not x.expected or x.expected==now) and valid(gs():GetGameMode(x.gi)) then
        local curSt=gs():GetGameState(x.gi)
        if x.travelFromWorld and x.travelFromWorld~="" and valid(curSt) and curSt:GetFullName()==x.travelFromWorld then
            return
        end
        x.active=now
        x.travelStartedAt=nil
        x.travelFromWorld=nil
        setLeavingFlag(false)
        log("Local level entered: "..now)
    end
end
local function prepareSafeLeave(x,why)
    if not x or x.preTornDown then return end
    x.preTornDown=true
    x.leaving=true
    x.leaveReason=why
    setLeavingFlag(true)
    appendBotFixLog(("[LEAVE] prepareSafeLeave reason=%s active=%s"):format(tostring(why),tostring(x.active)))
    if ModHost then pcall(ModHost.teardown,why) end
    if x.restoreHands then pcall(x.restoreHands,x) end
    if x.restorePosts and x.units then pcall(x.restorePosts,x.units) end
    if teardownUnits then pcall(teardownUnits,x,false) end
end
local function leave(x,why)
    if not x or x~=session or x.openLevelSent then return end
    prepareSafeLeave(x,why)
    track()
    if session~=x or not x.active or level(x.gi)~=x.active or not valid(gs():GetGameMode(x.gi)) then return end
    x.openLevelSent=true
    x.leaving=true
    log("Returning from "..x.active.." via "..why.." => "..x.path)
    ExecuteInGameThreadWithDelay(4500,function()
        if session==x then x.openLevelSent=false;safe(track) end
    end)
    -- Absolute travel drops any map-specific game options left from the local round.
    gs():OpenLevel(x.gi,FName(x.path,1),true,"")
end
local function isLeaveConfirmDialog(title,body)
    local both=(title or "").." "..(body or "")
    if both=="" then return false end
    -- Strictly exclude non-leave confirmation dialogs (Redeploy, Leave Unit/Squad, Switch Team, Kick)
    for _,bad in ipairs({"重新部署","redeploy","自杀","suicide","小队","部队","squad","unit","platoon","切换阵营","switch team","kick","踢出"}) do
        if both:find(bad,1,true) then return false end
    end
    for _,good in ipairs({
        "离开服务器","正在离开服务器","离开游戏","离开对局","离开本局","返回主菜单","退出到主菜单","退出至主菜单",
        "離開伺服器","離開遊戲","返回主選單","退出至主選單",
        "leave server","leaving server","leave the server","leave game","leave the game","leave match",
        "return to main menu","quit to main menu","exit to main menu","disconnect from server",
        "server verlassen","quitter le serveur","покинуть сервер","サーバーから退出","서버 나가기"
    }) do
        if both:find(good,1,true) then return true end
    end
    if (both:find("leave",1,true) and both:find("server",1,true))
        or (both:find("离开",1,true) and both:find("服务器",1,true))
        or (both:find("離開",1,true) and both:find("伺服器",1,true)) then
        return true
    end
    return false
end
local function dialogSubText(node)
    if not valid(node) then return "" end
    local parts={}
    local function push(s)
        if type(s)=="string" and s~="" then parts[#parts+1]=s end
    end
    local function tryField(o,f)
        local ok,v=pcall(function() return o[f] end)
        if not ok or v==nil then return end
        if type(v)=="string" then push(v); return end
        pcall(function()
            if valid(v) and v.GetText then push(str(v:GetText()))
            elseif v.ToString then push(v:ToString()) end
        end)
    end
    if node:IsA("/Script/UMG.TextBlock") or node:IsA("/Script/UMG.RichTextBlock") then
        pcall(function() push(str(node:GetText())) end)
    end
    for _,f in ipairs({"ButtonText","LabelText","Text","DisplayText","TitleText","TextBlock"}) do
        tryField(node,f)
    end
    local root=node
    if node:IsA("/Script/UMG.UserWidget") then
        local okR,rw=pcall(function() return node.WidgetTree and node.WidgetTree.RootWidget end)
        if okR and valid(rw) then root=rw end
    end
    local budget=14
    local function walk(cur,depth)
        if budget<=0 or depth>3 or not valid(cur) then return end
        budget=budget-1
        if cur:IsA("/Script/UMG.TextBlock") or cur:IsA("/Script/UMG.RichTextBlock") then
            pcall(function() push(str(cur:GetText())) end)
            return
        end
        if cur:IsA("/Script/UMG.PanelWidget") then
            local okN,cnt=pcall(function() return cur:GetChildrenCount() end)
            if okN and type(cnt)=="number" then
                for i=0,math.min(10,cnt)-1 do
                    if budget<=0 then break end
                    local okC,ch=pcall(function() return cur:GetChildAt(i) end)
                    if okC and valid(ch) then walk(ch,depth+1) end
                end
            end
        elseif cur:IsA("/Script/UMG.ContentWidget") then
            local okC,ch=pcall(function() return cur:GetContent() end)
            if okC and valid(ch) then walk(ch,depth+1) end
        end
    end
    if valid(root) then walk(root,0) end
    return table.concat(parts," "):gsub("%s+"," "):gsub("^%s+",""):gsub("%s+$","")
end
local function isCancelBtnLabel(s)
    if type(s)~="string" or s=="" then return false end
    local low=s:lower()
    for _,tok in ipairs({"否","取消","返回","关闭","cancel","back","close","decline","abort","nein","нет","いいえ","아니요"}) do
        if low:find(tok,1,true) then return true end
    end
    if low:find("%f[%a]no%f[%A]") or low:find("%f[%a]non%f[%A]") then return true end
    return false
end
local function isConfirmBtnLabel(s)
    if type(s)~="string" or s=="" then return false end
    local low=s:lower()
    for _,tok in ipairs({"是","确认","确定","离开","退出","confirm","accept","leave","quit","да","はい","예"}) do
        if low:find(tok,1,true) then return true end
    end
    if low:find("%f[%a]yes%f[%A]") or low:find("%f[%a]ok%f[%A]") or low:find("%f[%a]ja%f[%A]") or low:find("%f[%a]oui%f[%A]") then
        return true
    end
    return false
end
local function unwrapPressableBtn(w)
    if not valid(w) then return nil end
    if w:IsA("/Script/UMG.Button") then return w end
    for _,f in ipairs({"RootButton","Button","MainButton","InnerButton","ClickButton","SelectButton","NativeButton","Btn"}) do
        local ok,sub=pcall(function() return w[f] end)
        if ok and valid(sub) and sub:IsA("/Script/UMG.Button") then return sub end
    end
    if w:IsA("/Script/UMG.UserWidget") then
        local okR,root=pcall(function() return w.WidgetTree and w.WidgetTree.RootWidget end)
        if okR and valid(root) then
            local found,budget=nil,12
            local function walk(cur,depth)
                if found or budget<=0 or depth>3 or not valid(cur) then return end
                budget=budget-1
                if cur:IsA("/Script/UMG.Button") then found=cur; return end
                if cur:IsA("/Script/UMG.PanelWidget") then
                    local okN,cnt=pcall(function() return cur:GetChildrenCount() end)
                    if okN and type(cnt)=="number" then
                        for i=0,math.min(8,cnt)-1 do
                            local okC,ch=pcall(function() return cur:GetChildAt(i) end)
                            if okC and valid(ch) then walk(ch,depth+1) end
                        end
                    end
                elseif cur:IsA("/Script/UMG.ContentWidget") then
                    local okC,ch=pcall(function() return cur:GetContent() end)
                    if okC and valid(ch) then walk(ch,depth+1) end
                end
            end
            walk(root,0)
            if valid(found) then return found end
        end
    end
    return nil
end
local function collectLeaveConfirmButtons(w)
    local out,seen={},{}
    local function addBtn(ub,wrapper,lbl,src)
        if not valid(ub) then return end
        local okK,key=pcall(function() return ub:GetFullName() end)
        if not okK or not key or seen[key] then return end
        if isCancelBtnLabel(lbl) then return end
        seen[key]=true
        out[#out+1]={btn=ub,wrapper=wrapper,label=lbl or "",src=src or ""}
    end
    -- 1. Named confirm/YES properties (never Cancel/No!)
    for _,f in ipairs({"ConfirmButton","YesButton","AcceptButton","OkButton","OKButton","PrimaryButton","PositiveButton",
        "LeftButton","Button_Confirm","Button_Yes","Button_Accept","Button_OK","BtnConfirm","BtnYes","ConfirmBtn","YesBtn"}) do
        local ok,bw=pcall(function() return w[f] end)
        if ok and valid(bw) then
            local ub=unwrapPressableBtn(bw)
            if valid(ub) then
                local lbl=dialogSubText(bw)
                if lbl=="" then lbl=dialogSubText(ub) end
                addBtn(ub,bw,lbl,f)
            end
        end
    end
    -- 2. Walk WidgetTree to catch any UButton whose label or object name indicates YES/Confirm (excluding Cancel/No!)
    local okR,root=pcall(function() return w.WidgetTree and w.WidgetTree.RootWidget end)
    if okR and valid(root) then
        local budget=64
        local function walk(cur,depth)
            if budget<=0 or depth>6 or not valid(cur) then return end
            budget=budget-1
            if cur:IsA("/Script/UMG.Button") then
                local okP,par=pcall(function() return cur:GetParent() end)
                local lbl=dialogSubText(cur)
                if lbl=="" and okP and valid(par) then lbl=dialogSubText(par) end
                local okN,nm=pcall(function() return cur:GetFName():ToString():lower() end)
                local okPN,pnmVal=pcall(function() return valid(par) and par:GetFName():ToString():lower() or "" end)
                local pnm=(okPN and type(pnmVal)=="string") and pnmVal or ""
                local combo=(okN and nm or "").." "..pnm
                local badName=combo:find("cancel",1,true) or combo:find("decline",1,true) or combo:find("close",1,true)
                    or combo:find("back",1,true) or combo:find("right",1,true) or combo:find("%f[%a]no%f[%A]")
                local goodName=combo:find("confirm",1,true) or combo:find("yes",1,true) or combo:find("accept",1,true)
                    or combo:find("positive",1,true) or combo:find("%f[%a]ok%f[%A]")
                if not badName and not isCancelBtnLabel(lbl) and (isConfirmBtnLabel(lbl) or goodName) then
                    addBtn(cur,(okP and valid(par)) and par or cur,lbl,"tree:"..(okN and nm or "btn"))
                end
                return
            end
            if cur:IsA("/Script/UMG.UserWidget") and cur~=w then
                local ub=unwrapPressableBtn(cur)
                if valid(ub) then
                    local lbl=dialogSubText(cur)
                    local okN,nm=pcall(function() return cur:GetFName():ToString():lower() end)
                    local cn=okN and nm or ""
                    local badName=cn:find("cancel",1,true) or cn:find("decline",1,true) or cn:find("close",1,true)
                        or cn:find("back",1,true) or cn:find("right",1,true) or cn:find("%f[%a]no%f[%A]")
                    local goodName=cn:find("confirm",1,true) or cn:find("yes",1,true) or cn:find("accept",1,true)
                        or cn:find("positive",1,true) or cn:find("%f[%a]ok%f[%A]")
                    if not badName and not isCancelBtnLabel(lbl) and (isConfirmBtnLabel(lbl) or goodName) then
                        addBtn(ub,cur,lbl,"uw:"..cn)
                    end
                    return
                end
            end
            if cur:IsA("/Script/UMG.PanelWidget") then
                local okN,cnt=pcall(function() return cur:GetChildrenCount() end)
                if okN and type(cnt)=="number" then
                    for i=0,math.min(16,cnt)-1 do
                        if budget<=0 then break end
                        local okC,ch=pcall(function() return cur:GetChildAt(i) end)
                        if okC and valid(ch) then walk(ch,depth+1) end
                    end
                end
            elseif cur:IsA("/Script/UMG.ContentWidget") then
                local okC,ch=pcall(function() return cur:GetContent() end)
                if okC and valid(ch) then walk(ch,depth+1) end
            end
        end
        walk(root,0)
    end
    return out
end
local function armLeaveTimeout(x,why)
    if not x or x.openLevelSent or x.leaveTimeoutArmed then return end
    x.leaveTimeoutArmed=true
    ExecuteInGameThreadWithDelay(1800,function()
        if session==x and not x.openLevelSent then
            safe(leave,x,why)
        end
    end)
end
-- Check whether ESC pause menu, deployment screen, cursor, or post-match UI is active.
-- During active gameplay (bShowMouseCursor == false), skip all FindAllOf popup scans (0/sec!).
local function isPauseOrCursorActive(x)
    if not x then return false end
    if x.leaveConfirmDlg or x.leaving or x.preTornDown then return true end
    local vm=x.viewMatch
    if type(vm)=="string" and vm~="" and vm~="InProgress" then return true end
    if not valid(x.gi) then return false end
    local pc=x.cachedPC
    if not valid(pc) then
        local g=gs()
        pc=valid(g) and g:GetPlayerController(x.gi,0) or nil
        if valid(pc) then x.cachedPC=pc end
    end
    if not valid(pc) then return false end
    local okC,show=pcall(function() return pc.bShowMouseCursor==true end)
    if okC and show then return true end
    return false
end
-- Low-overhead monitor for ESC -> Leave Server -> YES button press.
-- Runs ZERO FindAllOf scans during active gameplay (bShowMouseCursor == false);
-- scans gently (~2Hz) only while mouse cursor / pause menu is open, tightening only once armed.
local function watchLeaveConfirmFast(x)
    if not x or x~=session or not x.active or x.preTornDown or x.openLevelSent then
        if x then x.leaveConfirmDlg=nil; x.leaveMouseDown=nil end
        return
    end
    local clickEdge=(x.leaveMouseDown==true)
    x.leaveMouseDown=nil
    local dlg=x.leaveConfirmDlg
    if dlg then
        local okV,vis=pcall(function() return valid(dlg.w) and dlg.w:IsVisible() end)
        if not (okV and vis) then
            x.leaveConfirmDlg=nil
            dlg=nil
        end
    end
    if not dlg then
        if not isPauseOrCursorActive(x) then
            x.leaveScanCd=0
            return
        end
        x.leaveScanCd=(x.leaveScanCd or 0)-1
        if x.leaveScanCd>0 and not clickEdge then return end
        x.leaveScanCd=15 -- ~500ms (~2Hz) while cursor/pause menu is shown; zero during active play
        for _,kind in ipairs({"PopupDialogWidget_C","NotifyPopupDialogWidget_C","HLLPopupDialogWidget","WGT_PopupDialog_C","WBP_PopupDialog_C"}) do
            for _,w in ipairs(FindAllOf(kind) or {}) do
                if valid(w) and w:IsVisible() and (w:IsInViewport() or valid(w:GetParent())) then
                    local okT,tVal=pcall(function() return valid(w.TitleText) and str(w.TitleText:GetText()):lower() or "" end)
                    local okB,bVal=pcall(function() return valid(w.BodyText) and str(w.BodyText:GetText()):lower() or "" end)
                    local title=(okT and type(tVal)=="string") and tVal or ""
                    local body=(okB and type(bVal)=="string") and bVal or ""
                    if title=="" and body=="" then body=dialogSubText(w):lower() end
                    local sig=kind.."|"..title:sub(1,48).."|"..body:sub(1,60)
                    if x.lastDialogSig~=sig then
                        x.lastDialogSig=sig
                        log(("PopupDialog visible %s title=%q body=%q"):format(kind,title:sub(1,48),body:sub(1,60)))
                    end
                    if isLeaveConfirmDialog(title,body) then
                        local btns=collectLeaveConfirmButtons(w)
                        local names={}
                        for _,b in ipairs(btns) do names[#names+1]=(b.src.."="..b.label) end
                        dlg={w=w,btns=btns,title=title}
                        x.leaveConfirmDlg=dlg
                        appendBotFixLog(("[LEAVE] LeaveConfirm dialog armed title=%q btns=%d [%s]"):format(
                            title:sub(1,48),#btns,table.concat(names,", ")))
                        break
                    end
                end
            end
            if dlg then break end
        end
    end
    if not dlg then return end
    if #dlg.btns==0 then
        dlg.btns=collectLeaveConfirmButtons(dlg.w)
    end
    for _,b in ipairs(dlg.btns) do
        if valid(b.btn) then
            local okP,pressed=pcall(function() return b.btn:IsPressed() end)
            local okH,hovered=pcall(function()
                return b.btn:IsHovered() or (valid(b.wrapper) and b.wrapper:IsHovered())
            end)
            if (okP and pressed) or (clickEdge and okH and hovered) then
                local tag=(b.label~="" and b.label or b.src)
                x.leaveConfirmDlg=nil
                prepareSafeLeave(x,"LeaveConfirm YES ("..tag..")")
                armLeaveTimeout(x,"LeaveConfirm timeout")
                return
            end
        end
    end
end
if Key and Key.LEFT_MOUSE_BUTTON and RegisterKeyBind then
    safe(function()
        RegisterKeyBind(Key.LEFT_MOUSE_BUTTON,function()
            local x=session
            if x and x.active and x.leaveConfirmDlg and not x.preTornDown then
                x.leaveMouseDown=true
                if ExecuteInGameThread then
                    ExecuteInGameThread(function() safe(watchLeaveConfirmFast,x) end)
                end
            end
        end)
    end)
end
-- Some offline rounds show the leaving progress dialog without dispatching
-- ShooterGameInstance:LeaveServer. Never treat the yes/no prompt as consent.
-- Runs ZERO FindAllOf scans during active gameplay; checks ~1Hz only when cursor/pause/post-match is active.
local function watchProgress()
    local x=session
    if not x or not x.active or x.openLevelSent then return end
    if not isPauseOrCursorActive(x) then x.waiting=0; return end
    local nowClock=(os and os.clock) and os.clock() or 0
    if nowClock<(x.progressScanAt or 0) then return end
    x.progressScanAt=nowClock+1.0
    local found=false
    for _,kind in ipairs({"PopupDialogWidget_C","NotifyPopupDialogWidget_C"}) do
        for _,w in ipairs(FindAllOf(kind) or {}) do
            if valid(w) and w:IsVisible() and (w:IsInViewport() or valid(w:GetParent())) then
                local title=valid(w.TitleText) and str(w.TitleText:GetText()):lower() or ""
                local body=valid(w.BodyText) and str(w.BodyText:GetText()):lower() or ""
                local leaving=title:find("正在离开服务器",1,true) or title:find("leaving server",1,true)
                local waiting=body:find("等待服务器响应",1,true) or body:find("waiting for server",1,true)
                if leaving and waiting then found=true end
                if not x.seenDialog then
                    log("Leave dialog check "..kind.." title="..tostring(leaving~=nil).." waiting="..tostring(waiting~=nil))
                    x.seenDialog=true
                end
            end
        end
    end
    if found then prepareSafeLeave(x,"watchProgress leaving dialog") end
    x.waiting=found and ((x.waiting or 0)+1) or 0
    if x.waiting>=3 then leave(x,"confirmed leave progress") end
end
-- Leave the native confirmation dialog intact. Immediately tear down local bots
-- & freeze C++ ticks BEFORE any exit / travel path unloads the world, and recover if travel stalls.
safe(function()
    local armed={}
    local function hookExit(fnPath,tag,withTimeout)
        local ok=pcall(function()
            RegisterHook(fnPath,function()
                local x=session
                if x and x.active and not x.preTornDown then
                    safe(prepareSafeLeave,x,tag)
                    if withTimeout then armLeaveTimeout(x,tag.." timeout") end
                end
            end)
        end)
        if ok then armed[#armed+1]=tag end
    end
    hookExit("/Script/HLL.ShooterGameInstance:LeaveServer","GI:LeaveServer",true)
    hookExit("/Script/HLL.ShooterGameInstance:ReturnToMainMenu","GI:ReturnToMainMenu",true)
    hookExit("/Script/HLL.ShooterGameInstance:ReturnToMainMenuHost","GI:ReturnToMainMenuHost",true)
    hookExit("/Script/HLL.ShooterGameInstance:TravelToMainMenu","GI:TravelToMainMenu",true)
    hookExit("/Script/HLL.ShooterGameInstance:DisconnectFromServer","GI:DisconnectFromServer",true)
    hookExit("/Script/HLL.ShooterGameInstance:HandleDisconnect","GI:HandleDisconnect",false)
    hookExit("/Script/HLL.ShooterGameInstance:EndSession","GI:EndSession",false)
    hookExit("/Script/HLL.ShooterGameInstance:QuitGame","GI:QuitGame",false)
    hookExit("/Script/Engine.GameInstance:ReturnToMainMenu","EngineGI:ReturnToMainMenu",true)
    hookExit("/Script/Engine.GameMode:ReturnToMainMenuHost","GM:ReturnToMainMenuHost",true)
    hookExit("/Script/Engine.GameModeBase:ReturnToMainMenuHost","GMB:ReturnToMainMenuHost",true)
    hookExit("/Script/HLL.ShooterGameMode:ReturnToMainMenuHost","ShooterGM:ReturnToMainMenuHost",true)
    hookExit("/Script/HLL.ShooterGameSession:ReturnToMainMenuHost","ShooterGSess:ReturnToMainMenuHost",true)
    hookExit("/Script/HLL.HLLGameSession:ReturnToMainMenuHost","HLLGSess:ReturnToMainMenuHost",true)
    hookExit("/Script/Engine.PlayerController:ClientReturnToMainMenu","PC:ClientReturnToMainMenu",true)
    hookExit("/Script/Engine.PlayerController:ClientReturnToMainMenuWithTextReason","PC:ClientReturnToMainMenuWithTextReason",true)
    hookExit("/Script/HLL.ShooterPlayerController:ClientReturnToMainMenu","SPC:ClientReturnToMainMenu",true)
    hookExit("/Script/HLL.ShooterPlayerController:ClientReturnToMainMenuWithTextReason","SPC:ClientReturnToMainMenuWithTextReason",true)
    hookExit("/Script/HLL.ShooterPlayerController:ReturnToMainMenu","SPC:ReturnToMainMenu",true)
    hookExit("/Script/HLL.ShooterPlayerController:LeaveServer","SPC:LeaveServer",true)
    hookExit("/Script/Engine.KismetSystemLibrary:QuitGame","KSL:QuitGame",false)
    -- Map-level travel pre-hooks (only when already inside an active match and leaving to MainMenu / another map)
    local function extractLevelStr(param)
        if param==nil then return "" end
        local ok,v=pcall(function() return param.get and param:get() or param end)
        if not ok or v==nil then return "" end
        if type(v)=="string" then return v:lower() end
        local okS,s=pcall(function() return v:ToString():lower() end)
        return (okS and type(s)=="string") and s or ""
    end
    local function hookTravel(fnPath,tag,argIdx)
        local ok=pcall(function()
            RegisterHook(fnPath,function(...)
                local x=session
                if not x or not x.active or x.preTornDown then return end
                local args={...}
                local target=extractLevelStr(args[argIdx])
                local leaf=target:match("([^/]+)$") or target
                if target=="" or target:find("mainmenu",1,true) or (x.home and leaf==x.home) or (leaf~="" and leaf~=x.active) then
                    safe(prepareSafeLeave,x,tag..":"..(leaf~="" and leaf or "?"))
                end
            end)
        end)
        if ok then armed[#armed+1]=tag end
    end
    hookTravel("/Script/Engine.GameplayStatics:OpenLevel","GS:OpenLevel",3)
    hookTravel("/Script/HLL.ShooterGameInstance:OpenLevelWithLoadingScreen","GI:OpenLevelWithLoadingScreen",2)
    -- UE4SS engine-level PreHooks (LoadMap / LocalPlayer::Exec / ProcessConsoleExec)
    if type(RegisterLoadMapPreHook)=="function" then
        local ok=pcall(function()
            RegisterLoadMapPreHook(function()
                local x=session
                if x and x.active and not x.preTornDown then
                    safe(prepareSafeLeave,x,"LoadMapPreHook")
                end
            end)
        end)
        if ok then armed[#armed+1]="LoadMapPreHook" end
    end
    local function isLeaveExecCmd(cmd)
        if type(cmd)~="string" or cmd=="" then return false end
        local low=cmd:lower():gsub("^%s+","")
        return low:find("^disconnect")~=nil or low:find("^open%s+")~=nil or low:find("^travel%s+")~=nil
            or low:find("^servertravel%s+")~=nil or low:find("mainmenu",1,true)~=nil
            or low:find("^returntomainmenu")~=nil or low:find("^leaveserver")~=nil
            or low=="quit" or low=="exit"
    end
    if type(RegisterULocalPlayerExecPreHook)=="function" then
        local ok=pcall(function()
            RegisterULocalPlayerExecPreHook(function(_,a,b)
                local x=session
                if not x or not x.active or x.preTornDown then return end
                local cmd=(type(b)=="string" and b) or (type(a)=="string" and a) or ""
                if isLeaveExecCmd(cmd) then
                    safe(prepareSafeLeave,x,"LocalPlayerExec:"..cmd:sub(1,40))
                end
            end)
        end)
        if ok then armed[#armed+1]="ULocalPlayerExecPreHook" end
    end
    if type(RegisterProcessConsoleExecPreHook)=="function" then
        local ok=pcall(function()
            RegisterProcessConsoleExecPreHook(function(_,cmd)
                local x=session
                if not x or not x.active or x.preTornDown then return end
                if isLeaveExecCmd(cmd) then
                    safe(prepareSafeLeave,x,"ConsoleExec:"..cmd:sub(1,40))
                end
            end)
        end)
        if ok then armed[#armed+1]="ProcessConsoleExecPreHook" end
    end
    log("LeaveServer/Exit recovery armed ("..#armed.."): "..table.concat(armed,", "))
end)
local function isValidMapTravelTarget(target)
    if type(target)~="string" or #target<7 or #target>512 then return false end
    if target:find("..",1,true) then return false end
    local base,query=target:match("^(/Game/[%w_/%-]+)%?(.+)$")
    if base then
        return query:match("^[%w_%?=/%.%-]+$")~=nil
    end
    return target:match("^/Game/[%w_/%-]+$")~=nil
end
local function extractTravelLeaf(target)
    if type(target)~="string" then return "" end
    local base=target:match("^([^%?]+)") or target
    return (base:match("([^/]+)$") or ""):lower()
end
local function launchLocalMapTarget(gi,target)
    if not valid(gi) or not isValidMapTravelTarget(target) then return false end
    local base,query=target:match("^([^%?]+)%?(.+)$")
    if query and #query>0 then
        -- Unified Scenario URL (%s?game=%s?mapkey=%s?scenario=%s):
        -- Try StartListenServer first; if engine expects OpenLevel options for query strings, invoke OpenLevel("listen?"..query).
        local ok=pcall(function() gi:StartListenServer(target) end)
        if ok then return true end
        local g=gs()
        if valid(g) then
            local ok2=pcall(function() g:OpenLevel(gi,FName(base,1),true,"listen?"..query) end)
            if ok2 then return true end
        end
        return false
    end
    gi:StartListenServer(target)
    return true
end
local retailMapsDiscovered=false
local retailMapsDiagLogged=false
local function discoverOfficialRetailMaps(gi,force)
    if retailMapsDiscovered and not force then return 0 end
    local regHelper=StaticFindObject("/Script/AssetRegistry.Default__AssetRegistryHelpers")
    local registry=(valid(regHelper)) and regHelper:GetAssetRegistry() or nil
    if valid(registry) then
        local okL,loading=pcall(function() return registry:IsLoadingAssets() end)
        if okL and loading and not force then
            return 0 -- AssetRegistry still scanning pak; retry on next MainMenu tick
        end
    end
    retailMapsDiscovered=true
    local discovered={}
    local seenUrl={}
    local diag={regOk=valid(registry),byClassWorld=0,byPathWorld=0,byPathMeta=0,liveMeta=0,liveScen=0,liveSubsys=0,errs={},samples={}}
    local function addSample(tag,s)
        if #diag.samples<80 and s and #s>0 then diag.samples[#diag.samples+1]=tag..":"..s end
    end
    local mapPatterns={
        {key="balaton",   cn="巴拉顿湖",   toks={"balaton","blt_l_","blt_s_","blt_","bal_l_","bal_s_","bal_"}},
        {key="tobruk",    cn="托布鲁克",   toks={"tobruk","tob_l_","tob_s_","tob_"}},
        {key="smolensk",  cn="斯摩棱斯克", toks={"smolensk","smol","smo_l_","smo_s_","smo_"}},
        {key="juno",      cn="朱诺海滩",   toks={"juno","jun_l_","jun_s_","jun_"}},
        {key="seelow",    cn="泽洛高地",   toks={"seelow","see_l_","see_s_","see_"}},
        {key="elsenborn", cn="艾森伯恩岭", toks={"elsenborn","elsenborne","ebr_l_","ebr_s_","elr_l_","elr_s_","ebr_","elr_"}},
        {key="mortain",   cn="莫尔坦",     toks={"mortain","mor_l_","mor_s_","mor_"}},
        {key="brecourt",  cn="布雷库尔庄园",toks={"brecourt","bre_l_","bre_s_","bre_"}},
        {key="hill400",  cn="400号高地",  toks={"hill400","hil_l_","hil_s_"}},
        {key="foy",       cn="佛依",       toks={"foy_","foy"}},
        {key="carentan",  cn="卡朗唐",     toks={"carentan","car_l_","car_s_"}},
        {key="kharkov",   cn="哈尔科夫",   toks={"kharkov","kha_l_","kha_s_"}},
        {key="sme",       cn="圣梅尔埃格利斯",toks={"stmereeglise","sme_l_","sme_s_"}},
        {key="smdm",      cn="圣玛丽德蒙特",toks={"stmariedumont","smdm_l_","smdm_s_"}},
        {key="omaha",     cn="奥马哈海滩", toks={"omahabeach","oma_l_","oma_s_"}},
        {key="kursk",     cn="库尔斯克",   toks={"kursk","kur_l_","kur_s_"}},
        {key="driel",     cn="德里尔",     toks={"driel","drl_l_","drl_s_"}},
        {key="stalingrad",cn="斯大林格勒", toks={"stalingrad","sta_l_","sta_s_"}},
        {key="utah",      cn="犹他海滩",   toks={"utahbeach","uta_l_","uta_s_"}},
        {key="phl",       cn="紫心小道",   toks={"purpleheartlane","phl_l_","phl_s_"}},
        {key="hurtgen",   cn="许特根森林", toks={"hurtgen","hur_l_","hur_s_"}},
        {key="elalamein", cn="阿拉曼",     toks={"elalamein","ela_l_","ela_s_"}},
        {key="remagen",   cn="雷马根",     toks={"remagen","rem_l_","rem_s_"}},
    }
    local function classifyMapKey(s)
        local lo=tostring(s or ""):lower()
        for _,mp in ipairs(mapPatterns) do
            for _,tk in ipairs(mp.toks) do
                if lo:find(tk,1,true) then return mp.key,mp.cn end
            end
        end
        return nil,nil
    end
    local function classifyMode(s,explicitAtk)
        -- Use leaf/scenario name rather than parent country directory (/GER/, /RUS/, /FRA/) to avoid false attacker hits!
        local raw=tostring(s or "")
        local leaf=raw:match("([^/]+)$") or raw
        local lo=leaf:lower()
        if lo:find("conquest",1,true) or lo:find("control",1,true) then return "conq","征服",0 end
        if lo:find("skirmish",1,true) or lo:find("_skm",1,true) or lo:find("_s_19",1,true) then return "skir","遭遇战",0 end
        if lo:find("objective",1,true) or lo:find("brecourt",1,true) then return "obj","目标战",0 end
        if lo:find("offensive",1,true) or lo:find("_off_",1,true) or lo:find("_off",1,true) then
            local atk=explicitAtk
            if not atk or (atk~=1 and atk~=2) then
                atk=1
                local hasGer=lo:find("ger",1,true)~=nil or lo:find("axis",1,true)~=nil or lo:find("dak",1,true)~=nil
                local hasAll=lo:find("us",1,true)~=nil or lo:find("rus",1,true)~=nil or lo:find("sov",1,true)~=nil
                    or lo:find("uk",1,true)~=nil or lo:find("cw",1,true)~=nil or lo:find("brit",1,true)~=nil
                    or lo:find("can",1,true)~=nil or lo:find("allies",1,true)~=nil or lo:find("8th",1,true)~=nil
                if hasAll and not hasGer then atk=2 end
            end
            return "off","进攻",atk
        end
        if lo:find("warfare",1,true) then return "war","战争",0 end
        return nil,nil,0
    end
    local function classifyWeather(s)
        local raw=tostring(s or "")
        local leaf=raw:match("([^/]+)$") or raw
        local lo=leaf:lower()
        if lo:find("night",1,true) then return "night","夜间" end
        if lo:find("dusk",1,true) then return "dusk","黄昏" end
        if lo:find("dawn",1,true) then return "dawn","黎明" end
        if lo:find("evening",1,true) then return "evening","傍晚" end
        if lo:find("morning",1,true) then return "morning","清晨" end
        if lo:find("rain",1,true) then return "rain","雨天" end
        if lo:find("overcast",1,true) or lo:find("fog",1,true) or lo:find("cloudy",1,true) then return "overcast","阴天" end
        if lo:find("day",1,true) then return "day","白天" end
        return "std","标准"
    end
    local function addDiscovered(mapKey,cnName,modeKey,modeCn,atk,wthKey,wthCn,url,labelTxt)
        if not mapKey or not modeKey or not isValidMapTravelTarget(url) then return end
        local sig=url:lower()
        if seenUrl[sig] then return end
        seenUrl[sig]=true
        discovered[#discovered+1]={
            mapKey=mapKey,cn=cnName,mode=modeKey,modeCn=modeCn,
            atk=atk or 0,wth=wthKey,wthCn=wthCn,url=url,label=labelTxt or wthCn
        }
        -- Hydrate matching "info" placeholder rows in in-game Enlist catalog!
        for _,row in ipairs(catalog) do
            if row[1]==cnName and row[2]==modeCn then
                for _,entry in ipairs(row[3]) do
                    if entry[2]=="info" then
                        local eTxt=tostring(entry[1] or "")
                        local atkMatch=(modeKey~="off")
                            or (atk==1 and eTxt:find("德军",1,true)~=nil)
                            or (atk==2 and (eTxt:find("美军",1,true) or eTxt:find("苏军",1,true) or eTxt:find("英军",1,true) or eTxt:find("加军",1,true)))
                        local wthMatch=(eTxt:find(wthCn,1,true)~=nil) or (wthKey=="std" and (eTxt=="标准" or eTxt=="德军" or eTxt=="美军" or eTxt=="苏军" or eTxt=="英军" or eTxt=="加军"))
                        if atkMatch and wthMatch then
                            entry[2]="level"
                            entry[3]=url
                            break
                        end
                    end
                end
            end
        end
    end
    local persistentByMapKey={}
    local persistentByDir={}
    local function considerWorldPkg(pk)
        if type(pk)~="string" or #pk<12 then return end
        local lo=pk:lower()
        local isSubDir=lo:find("/art/",1,true) or lo:find("/bo/",1,true) or lo:find("/ls/",1,true)
            or lo:find("/fx/",1,true) or lo:find("/audio/",1,true) or lo:find("/gameplay/",1,true)
            or lo:find("/gp/",1,true) or lo:find("/lighting/",1,true) or lo:find("/temp/",1,true)
            or lo:find("/test/",1,true) or lo:find("deprect",1,true) or lo:find("deprecat",1,true)
            or lo:find("frontend",1,true) or lo:find("mainmenu",1,true)
        -- Track unified *_Persistent / *_P / top-level Scenario map roots (including Seelow SEE_L_1945!)
        if not isSubDir then
            local parentDir=pk:match("^(/Game/_BNW/Maps/[^/]+/[^/]+)/[^/]+$")
            local isPers=(lo:find("_persistent",1,true)~=nil) or (lo:match("_p$")~=nil)
            if parentDir and (isPers or (not lo:find("_warfare",1,true) and not lo:find("_offensive",1,true) and not lo:find("_skirmish",1,true) and not lo:find("_conquest",1,true) and not lo:find("_art",1,true) and not lo:find("_gp",1,true) and not lo:find("_meta",1,true))) then
                if isPers or not persistentByDir[parentDir:lower()] then
                    persistentByDir[parentDir:lower()]=pk
                end
                local mk,_=classifyMapKey(pk)
                if mk and (isPers or not persistentByMapKey[mk]) then
                    persistentByMapKey[mk]=pk
                    addSample("Persistent",mk.."="..pk)
                end
                if isPers then return end
            end
            if lo:find("brecourt",1,true) or lo:find("bre_",1,true) or lo:find("see_l_",1,true) or lo:find("see_s_",1,true)
                or (lo:find("foy",1,true) and (lo:find("skirmish",1,true) or lo:find("conquest",1,true) or lo:find("foy_s_",1,true) or lo:find("foy_l_",1,true)))
                or (lo:find("kharkov",1,true) and (lo:find("skirmish",1,true) or lo:find("kha_s_",1,true)))
                or (lo:find("kursk",1,true) and (lo:find("conquest",1,true) or lo:find("kur_l_",1,true)))
                or (lo:find("driel",1,true) and (lo:find("conquest",1,true) or lo:find("drl_l_",1,true)))
                or (lo:find("hill400",1,true) and lo:find("night",1,true)) then
                addSample("ProbeWorld",pk)
            end
        end
        -- Reject streaming sublevels, GP/Temp/Lighting/Test/Deprecated folders
        if isSubDir
            or lo:find("_gp",1,true) or lo:find("conquestgp",1,true) or lo:find("_meta",1,true)
            or lo:find("_grid",1,true) or lo:find("_hqbo",1,true) or lo:find("_temp",1,true)
            or lo:find("_art",1,true) or lo:find("_geo",1,true) or lo:find("_audio",1,true)
            or lo:find("_lighting",1,true) or lo:find("_sublevel",1,true) or lo:find("_weather",1,true)
            or lo:find("_collision",1,true) or lo:find("_vfx",1,true)
            or lo:find("_foliage",1,true) or lo:find("_hlod",1,true)
            or lo:find("_landscape",1,true) or lo:find("_props",1,true)
            or lo:find("_decals",1,true) or lo:find("_sound",1,true)
            or lo:find("practice",1,true) or lo:find("training",1,true) then
            return
        end
        local mk,cn=classifyMapKey(pk)
        local modeK,modeCn,atk=classifyMode(pk)
        if mk and modeK then
            local wk,wcn=classifyWeather(pk)
            addDiscovered(mk,cn,modeK,modeCn,atk,wk,wcn,pk,wcn)
        end
    end
    local function extractAssetPropStr(obj,propName)
        local ok,v=pcall(function() return obj[propName] end)
        if not ok or v==nil then return "" end
        if type(v)=="string" then return v end
        local okS,s=pcall(function()
            if type(v)=="userdata" then
                if v.ToString then return v:ToString() end
                if v.GetFullName then return v:GetFullName() end
            end
            return tostring(v)
        end)
        return (okS and type(s)=="string") and s or ""
    end
    local function unwrapAssetData(v)
        if v==nil then return nil end
        local okG,g=pcall(function() return v:get() end)
        if okG and g~=nil then return g end
        return v
    end
    local okRun,errRun=pcall(function()
        -- Pass 1: AssetRegistry by class World -> legacy standalone .umap maps + *_Persistent map roots
        if valid(registry) then
            local worldRows={}
            local okW,errW=pcall(function() registry:GetAssetsByClass(FName("World",1),worldRows,true) end)
            if not okW then diag.errs[#diag.errs+1]="GetAssetsByClass(World):"..tostring(errW) end
            diag.byClassWorld=(type(worldRows)=="table") and #worldRows or 0
            for i=1,diag.byClassWorld do
                local v=unwrapAssetData(worldRows[i])
                local pk=""
                if v~=nil then
                    local okP,pStr=pcall(function() return v.PackageName:ToString() end)
                    if okP and type(pStr)=="string" then pk=pStr end
                end
                if pk:sub(1,11)=="/Game/Maps/" or pk:sub(1,16)=="/Game/_BNW/Maps/" then
                    considerWorldPkg(pk)
                end
            end
            -- Also inspect DataTables matching MapMeta to learn exact mapkey -> PersistentLevel + MapMetaDataAsset mapping!
            local dtRows={}
            pcall(function() registry:GetAssetsByClass(FName("DataTable",1),dtRows,true) end)
            for i=1,(type(dtRows)=="table" and #dtRows or 0) do
                local v=unwrapAssetData(dtRows[i])
                if v~=nil then
                    local pk=pcall(function() return v.PackageName:ToString() end) and v.PackageName:ToString() or ""
                    local an=pcall(function() return v.AssetName:ToString() end) and v.AssetName:ToString() or ""
                    local lo=(pk.." "..an):lower()
                    if lo:find("mapmeta",1,true) or lo:find("maptable",1,true) or lo:find("scenario",1,true) or lo:find("brecourt",1,true) then
                        addSample("DT",pk.."."..an)
                    end
                end
            end
        end
        -- Check already-loaded DataTables (especially DT_MapMetaTable!) for 100% EXACT mapkey -> PersistentLevel + MapMetaDataAsset!
        local mapKeyByMetaName={}
        local mapKeyByMapKey={}
        local persistentByMapKeyDT={}
        for _,dt in ipairs(FindAllOf("DataTable") or {}) do
            if valid(dt) then
                local dtName=pcall(function() return dt:GetFullName() end) and dt:GetFullName() or ""
                if dtName:lower():find("dt_mapmetatable",1,true) or dtName:lower():find("mapmetatable",1,true) then
                    addSample("LoadedDT",dtName)
                    local dtRowCnt=0
                    -- Primary: UE4SS UDataTable:ForEachRow(fn(rowName, rowData))
                    pcall(function()
                        dt:ForEachRow(function(rowName,rowData)
                            dtRowCnt=dtRowCnt+1
                            local rk=tostring(rowName or "")
                            local mmStr=""
                            local plStr=""
                            pcall(function()
                                local mm=rowData.MapMetaDataAsset
                                if mm~=nil then
                                    if type(mm)=="userdata" and mm.GetFullName then mmStr=mm:GetFullName()
                                    elseif type(mm)=="userdata" and mm.ToString then mmStr=mm:ToString()
                                    else mmStr=tostring(mm) end
                                end
                            end)
                            pcall(function()
                                local pl=rowData.PersistentLevel
                                if pl~=nil then
                                    if type(pl)=="userdata" and pl.ToString then plStr=pl:ToString()
                                    elseif type(pl)=="userdata" and pl.GetFullName then plStr=pl:GetFullName()
                                    else plStr=tostring(pl) end
                                end
                            end)
                            addSample("DTRow"..dtRowCnt,rk.." | meta="..mmStr.." | pl="..plStr)
                            if #rk>0 then
                                local rmk,_=classifyMapKey(rk.." "..mmStr.." "..plStr)
                                local rkLo=rk:lower()
                                if rmk and not rkLo:find("test",1,true) and not rkLo:find("deprecat",1,true) and not rkLo:find("deprect",1,true) then
                                    if not mapKeyByMapKey[rmk] then mapKeyByMapKey[rmk]=rk end
                                    local plPkg=plStr:match("(/Game/[%w_/%-]+)")
                                    if plPkg and #plPkg>6 and not persistentByMapKeyDT[rmk] then
                                        persistentByMapKeyDT[rmk]=plPkg
                                    end
                                end
                                local mLeaf=mmStr:match("([^/%.]+)$")
                                if mLeaf and #mLeaf>0 then mapKeyByMetaName[mLeaf:lower()]=rk end
                            end
                        end)
                    end)
                    -- Fallback: UDataTableFunctionLibrary::GetDataTableRowNames(dt, outNames)
                    if dtRowCnt==0 then
                        pcall(function()
                            local dtLib=StaticFindObject("/Script/Engine.Default__DataTableFunctionLibrary")
                            if valid(dtLib) then
                                local outNames={}
                                dtLib:GetDataTableRowNames(dt,outNames)
                                for i=1,(type(outNames)=="table" and #outNames or 0) do
                                    local nv=unwrapAssetData(outNames[i])
                                    local rk=(nv and nv.ToString) and nv:ToString() or tostring(nv or "")
                                    if #rk>0 then
                                        dtRowCnt=dtRowCnt+1
                                        addSample("DTName"..dtRowCnt,rk)
                                        local rmk,_=classifyMapKey(rk)
                                        local rkLo=rk:lower()
                                        if rmk and not rkLo:find("test",1,true) and not rkLo:find("deprecat",1,true) and not rkLo:find("deprect",1,true) and not mapKeyByMapKey[rmk] then
                                            mapKeyByMapKey[rmk]=rk
                                        end
                                    end
                                end
                            end
                        end)
                    end
                    addSample("DTRowTotal",tostring(dtRowCnt))
                end
            end
        end
        -- Pass 2: Extract ALL modern retail maps & scenarios from UMapMetaDataAsset.Scenarios!
        -- Exact engine URL format (verified at RVA 0xa84fa1): %s?game=%s?mapkey=%s?scenario=%s
        local metaSources={}
        for _,sub in ipairs(FindAllOf("MapLoadingSubsystem") or {}) do
            if valid(sub) then
                diag.liveSubsys=diag.liveSubsys+1
                pcall(function()
                    local lm=sub.LoadedMapMetas
                    if lm then
                        lm:ForEach(function(k,v)
                            local mObj=nil
                            pcall(function() mObj=v:get() end)
                            if not valid(mObj) and valid(v) then mObj=v end
                            if valid(mObj) then metaSources[#metaSources+1]=mObj end
                        end)
                    end
                end)
            end
        end
        if #metaSources==0 then
            for _,m in ipairs(FindAllOf("MapMetaDataAsset") or {}) do
                if valid(m) then metaSources[#metaSources+1]=m end
            end
        end
        local scenSampleCnt=0
        for _,m in ipairs(metaSources) do
            if valid(m) then
                diag.liveMeta=diag.liveMeta+1
                local mfn=pcall(function() return m:GetFullName() end) and m:GetFullName() or ""
                local mLeaf=pcall(function() return m:GetFName():ToString() end) and m:GetFName():ToString() or ""
                if not mfn:lower():find("/test/",1,true) then
                    local mid=extractAssetPropStr(m,"MapId")
                    local mname=extractAssetPropStr(m,"MapFriendlyName")
                    local mk,cn=classifyMapKey(mfn.." "..mid.." "..mname)
                    local metaDir=mfn:match("(/Game/_BNW/Maps/[^/]+/[^/]+)/")
                    local pLvl=(mk and persistentByMapKeyDT[mk]) or (metaDir and persistentByDir[metaDir:lower()]) or (mk and persistentByMapKey[mk]) or ""
                    -- CRITICAL: mapkey MUST be the exact DT_MapMetaTable row key (e.g. Balaton/Tobruk/Juno/etc.), NOT MapId=DEV_R!
                    local mapKeyParam=(#mLeaf>0 and mapKeyByMetaName[mLeaf:lower()]) or (mk and mapKeyByMapKey[mk]) or mid
                    if #pLvl>6 and #mapKeyParam>0 and mk then
                        pcall(function()
                            local scs=m.Scenarios
                            if scs then
                                scs:ForEach(function(_,v)
                                    local scObj=nil
                                    pcall(function() scObj=v:get() end)
                                    if not valid(scObj) and valid(v) then scObj=v end
                                    if valid(scObj) then
                                        diag.liveScen=diag.liveScen+1
                                        local scenKey=extractAssetPropStr(scObj,"ScenarioKey")
                                        local scName=pcall(function() return scObj:GetFName():ToString() end) and scObj:GetFName():ToString() or ""
                                        if #scenKey==0 then scenKey=scName end
                                        local gm=nil; pcall(function() gm=scObj.GameModeMetaDataAsset end)
                                        local vr=nil; pcall(function() vr=scObj.VariantMetaDataAsset end)
                                        local gameClassPath=""
                                        local atkOverride=nil
                                        local isConq=false
                                        if valid(gm) then
                                            local okG,gCls=pcall(function() return gm.GameMode end)
                                            if okG and valid(gCls) then
                                                local gfn=pcall(function() return gCls:GetFullName() end) and gCls:GetFullName() or ""
                                                -- "BlueprintGeneratedClass /Game/.../BP_X.BP_X_C" or "Class /Script/HLL.HLLWarfareGameMode"
                                                gameClassPath=gfn:match("(/[A-Za-z0-9_/%-%.]+)$") or ""
                                            end
                                            local okC,cVal=pcall(function() return gm.bUseConquestRuleset end)
                                            if okC and cVal==true then isConq=true end
                                            local okA,aVal=pcall(function() return gm.AttackingTeam end)
                                            if okA and type(aVal)=="number" then
                                                -- ETeam: 0=None, 1=Axis(GER), 2=Allies
                                                if aVal==1 or aVal==2 then atkOverride=aVal end
                                            end
                                        end
                                        local varHint=""
                                        if valid(vr) then
                                            local vfn=pcall(function() return vr:GetFName():ToString() end) and vr:GetFName():ToString() or ""
                                            local okN,isN=pcall(function() return vr.bIsNightMap end)
                                            local tod=extractAssetPropStr(vr,"TOD")
                                            local envW=extractAssetPropStr(vr,"EnvironmentWeatherType")
                                            varHint=vfn.." "..tod.." "..envW..(okN and isN and " night" or "")
                                        end
                                        local modeK,modeCn,atk
                                        if isConq then
                                            modeK,modeCn,atk="conq","征服",0
                                        else
                                            modeK,modeCn,atk=classifyMode(scenKey.." "..scName,atkOverride)
                                        end
                                        local wk,wcn=classifyWeather(scenKey.." "..varHint.." "..scName)
                                        local fullUrl=pLvl
                                        if #gameClassPath>0 then
                                            fullUrl=pLvl.."?game="..gameClassPath.."?mapkey="..mapKeyParam.."?scenario="..scenKey
                                        else
                                            fullUrl=pLvl.."?mapkey="..mapKeyParam.."?scenario="..scenKey
                                        end
                                        if scenSampleCnt<16 then
                                            scenSampleCnt=scenSampleCnt+1
                                            addSample("ScenURL"..scenSampleCnt,mk.."["..tostring(modeK).."/"..tostring(atk).."/"..tostring(wk).."] "..fullUrl)
                                        end
                                        if modeK then
                                            addDiscovered(mk,cn,modeK,modeCn,atk,wk,wcn,fullUrl,wcn)
                                        end
                                    end
                                end)
                            end
                        end)
                    end
                end
            end
        end
    end)
    if not okRun then diag.errs[#diag.errs+1]="outer:"..tostring(errRun) end
    if not retailMapsDiagLogged or force then
        retailMapsDiagLogged=true
        local msg=("RetailMapDiscovery: found=%d regOk=%s byClassWorld=%d byPathWorld=%d byPathMeta=%d liveMeta=%d liveScen=%d liveSubsys=%d errs=%d"):format(
            #discovered,tostring(diag.regOk),diag.byClassWorld,diag.byPathWorld,diag.byPathMeta,
            diag.liveMeta,diag.liveScen,diag.liveSubsys,#diag.errs)
        log(msg)
        appendBotFixLog(msg)
        if #diag.errs>0 then
            appendBotFixLog("RetailMapDiscovery errs: "..table.concat(diag.errs," | "))
        end
        if #diag.samples>0 then
            for i=1,#diag.samples do
                appendBotFixLog("RetailMapDiscovery sample["..i.."]: "..diag.samples[i])
            end
        end
    end
    if #discovered>0 and io and io.open then
        local d=findBotFixDir()
        if d then
            pcall(function()
                local tmp=d.."discovered_maps.tsv.tmp"
                local dst=d.."discovered_maps.tsv"
                local f=io.open(tmp,"w")
                if f then
                    f:write("# MapKey\tMode\tAttacker\tWeather\tLabel\tLaunchURL\n")
                    for _,it in ipairs(discovered) do
                        f:write(("%s\t%s\t%d\t%s\t%s\t%s\n"):format(
                            it.mapKey,it.mode,it.atk,it.wth,it.label,it.url))
                    end
                    f:close()
                    if os and os.remove then pcall(os.remove,dst) end
                    if os and os.rename then pcall(os.rename,tmp,dst) end
                end
            end)
        end
        log("RetailMapDiscovery: exported "..#discovered.." official map layers to discovered_maps.tsv")
        appendBotFixLog("RetailMapDiscovery: exported "..#discovered.." official map layers to discovered_maps.tsv")
    end
    return #discovered
end
local function join(s)
    if not s or state~=s or not s.open or not s.selected or s.busy or not valid(s.menu) or not s.menu:IsInViewport()
        or (s.menu.CurrentPage~=s.gate and s.menu.CurrentPage~=s.enlistPage and s.menu.CurrentPage~=s.restoredPage) or s.menu.PanelSwitcher:GetActiveWidgetIndex()~=s.native then return end
    local item=s.selected
    local v=item.row[3][item.k]
    if v[2]=="info" then return end
    local gi=gs():GetGameInstance(s.menu)
    assert(valid(gi) and gi:IsA("/Script/HLL.ShooterGameInstance"),"No local game instance")
    local target=v[3]
    local action
    local x={gi=gi,home=level(gi),path="/Game/Maps/MainMenu",round=true,explorer=false}
    local path=str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)")
    if path and path:match("([^/]+)$"):lower()==x.home then x.path=path end
    if v[2]=="level" and isValidMapTravelTarget(target) then
        x.expected=extractTravelLeaf(target)
        x.isScenarioUrl=(target:find("?",1,true)~=nil)
        x.travelUrl=target
        -- Keep the exact cooked map, including its scenario and time of day.
        x.listen=true; x.scenario=item.row[2]
        if x.listen then
            action=function()
                safe(indexAndPreloadCustomFactionAbilities,target)
                log("Local StartListenServer map="..target)
                launchLocalMapTarget(gi,target)
            end
        else
            action=function() gi:OpenLevelWithLoadingScreen(target) end
        end
    else return end
    s.busy=true;session=x
    log(("Local request "..label(item.row).." "..v[1].." => ")..target.." home="..x.home)
    ExecuteInGameThreadWithDelay(15000,function()
        if session==x and not x.active then
            safe(track)
            if session==x and not x.active and valid(gi) and level(gi)==x.home then
                session=nil;s.busy=false
                if state==s and valid(s.b) then txt(s.b.ServerDetails_ServerQueueData,uiText("stillMenu")) end
            end
        end
    end)
    if not safe(action) then
        s.busy=false;session=nil
        txt(s.b.ServerDetails_ServerQueueData,uiText("openFail"))
    end
end
local images={
    ["佛依"]="Foy",["400号高地"]="Hill400",["卡朗唐"]="Carentan",["哈尔科夫"]="Kharkov",
    ["圣梅尔埃格利斯"]="SME",["圣玛丽德蒙特"]="SMDM",["奥马哈海滩"]="Omaha",["巴拉顿湖"]="BAL",
    ["库尔斯克"]="Kursk",["德里尔"]="Driel",["托布鲁克"]="TOB",["斯大林格勒"]="STA_V2",
    ["斯摩棱斯克"]="SMOL",["朱诺海滩"]="JUNO",["泽洛高地"]="Seelow",["布雷库尔庄园"]="Brecourt",
    ["犹他海滩"]="Utah",["紫心小道"]="PHL",
    ["艾森伯恩岭"]="EBR",["莫尔坦"]="Mortain",["许特根森林"]="Hurtgen_Forest",["阿拉曼"]="El_Alamein",["雷马根"]="REM"
}
local function art(s,name)
    local code=images[name]
    if not code then return end
    if s.textures[code]==nil then
        local id=code.."_Day_SB"
        local path="/Game/_BNW/UI/Loading_Screen/Backgrounds_Compressed/"..id.."."..id
        local texture=StaticFindObject(path)
        if not valid(texture) then texture=LoadAsset(path) end
        s.textures[code]=valid(texture) and texture or false
    end
    return s.textures[code]
end
local function showImage(w,obj)
    if not valid(w) then return end
    if valid(obj) then w:SetBrushFromTexture(obj,false);w:SetVisibility(3) else w:SetVisibility(2) end
end
-- Native row is the visual content, not a fabricated online search result.
-- An unbound outer button handles input, so the original SelectAndJoin never runs.
local function input(s,parent)
    local button=StaticConstructObject(s.buttonClass,s.tree)
    assert(valid(button),"UMG Button missing")
    button:SetBackgroundColor(rgba(1,1,1,0))
    local slot=parent:AddChild(button)
    if valid(slot) then
        safe(function() slot:SetHorizontalAlignment(0) end)
        safe(function() slot:SetVerticalAlignment(0) end)
    end
    return button
end
local function widget(s,kind)
    local cls=StaticFindObject("/Script/UMG."..kind)
    assert(valid(cls),kind.." unavailable")
    local o=StaticConstructObject(cls,s.tree)
    assert(valid(o),"Cannot create "..kind)
    return o
end
local function joinControls(s,b)
    local bounds=widget(s,"SizeBox")
    bounds:SetWidthOverride(366)
    bounds:SetHeightOverride(48)
    local layer=widget(s,"Overlay")
    s.layerRoot=bounds;s.joinParent=b.JoinButton:GetParent()
    local outer=s.joinParent:AddChild(bounds)
    safe(function() outer:SetHorizontalAlignment(0);outer:SetVerticalAlignment(0) end)
    local inner=bounds:AddChild(layer)
    inner:SetHorizontalAlignment(0);inner:SetVerticalAlignment(0)
    s.join=input(s,layer)
    s.join:SetToolTipText(FText(uiText("joinTip")))
end
local function style(item,selected)
    local c=selected and gold or white
    for _,name in ipairs({"ServerName","PlayerCount","MapName","ModeName","Ping"}) do
        local w=item.view[name]
        if valid(w) then w:SetColorAndOpacity({SpecifiedColor=c,ColorUseRule=0}) end
    end
    if valid(item.view.RootBorder) then
        item.view.RootBorder:SetBrushColor(selected and rgba(.19,.22,.28,.9) or rgba(.065,.08,.11,.55))
    end
end
local function selectRow(s,item,keepVariant)
    if s.selected==item then
        if not keepVariant then item.k=item.k%#item.row[3]+1 end
    elseif s.selected then safe(style,s.selected,false) end
    s.selected=item
    local b=s.b
    local row=item.row
    local v=row[3][item.k]
    local can=v[2]~="info"
    local mName=displayMap(row[1])
    local vName=displayVariant(v[1])
    local suffix=#row[3]>1 and ("   "..item.k.."/"..#row[3].."  ·  "..uiText("cycle")) or ""
    safe(style,item,true)
    txt(item.view.MapName,mName.."   /   "..vName)
    txt(b.ServerDetails_MapName,mName)
    txt(b.ServerDetails_GameMode,displayMode(row))
    txt(b.ServerDetails_PlayerCount,"0")
    txt(b.ServerDetails_Ping,"0")
    txt(b.ServerDetails_MatchTimer,"--:--")
    txt(b.ServerDetails_OffensiveModeAttackingFaction,vName)
    txt(b.ServerDetails_ServerQueueData,(can and (uiText("locTag").."  ·  ") or (uiText("noEntry").."  ·  "))..vName..suffix)
    txt(b.JoinServerText,can and uiText("joinBtn") or uiText("catOnly"))
    s.join:SetIsEnabled(can)
    safe(showImage,b.ServerInfoImage,item.img)
end
local function applyRowLang(item)
    local w,row=item.view,item.row
    if not valid(w) then return end
    txt(w.ServerName,label(row))
    txt(w.MapName,displayMap(row[1]))
    txt(w.ModeName,displayMode(row))
    txt(w.OffensiveModeAttackingFaction,row[3][1][2]=="info" and uiText("catOnly") or uiText("locTag"))
end
local function refreshEnlistLang(s)
    local lang=syncEnlistLang()
    if s.lang==lang then return end
    s.lang=lang
    if s.items then
        for _,item in ipairs(s.items) do applyRowLang(item) end
    end
    if valid(s.join) then s.join:SetToolTipText(FText(uiText("joinTip"))) end
    if s.selected then selectRow(s,s.selected,true) end
    if valid(s.b) and s.items then
        txt(s.b.ServerFoundText,uiText("srvFmt"):format(#s.items))
        txt(s.b.ActiveFilterText,uiText("flt"))
    end
    safe(function()
        if valid(s.menu) and valid(s.menu.NavHeader) then txt(s.menu.PageTitleText,uiText("page")) end
    end)
end
local function addRow(s,row)
    local w=s.lib:Create(s.menu,s.rowClass,s.pc)
    assert(valid(w),"WGT_ServerListItem_V2 creation failed")
    local click=input(s,s.list)
    local slot=click:AddChild(w)
    w:SetVisibility(3)
    safe(function()
        slot:SetHorizontalAlignment(0);slot:SetVerticalAlignment(0)
        slot:SetPadding({Left=0,Top=0,Right=0,Bottom=0})
    end)
    txt(w.PlayerCount,"0");txt(w.MaxPlayerCount,"/ 81");txt(w.Ping,"0")
    for _,key in ipairs({"PasswordWidget","HistoryClearButton","ExpMultiplier_Overlay","LastTimePlayedText"}) do hide(w[key]) end
    disable(w.FavouriteToggle)
    local item={row=row,k=1,view=w,box=click}
    applyRowLang(item)
    safe(function() item.img=art(s,row[1]);showImage(w.ServerThumbnail,item.img) end)
    s.items[#s.items+1]=item
end
local function lock(b)
    b.bRefreshQueued=false
    b.bSearchButtonPressed=false
    for _,key in ipairs({"ServerNameFilter","QuickFiltersContainer","TabbedButtonContainer","SortColumn_Map",
        "SortColumn_Mode","SortColumn_Ping","SortColumn_Players","SortColumn_Server"}) do disable(b[key]) end
    hide(b.FilterPage)
    hide(b.CustomSettingsVB)
    for _,key in ipairs({"ServerListSwitcher","ServerListContentsSwitcher","ServerDetailsSwitcher"}) do
        local sw=b[key]
        if valid(sw) and sw:GetActiveWidgetIndex()~=0 then sw:SetActiveWidgetIndex(0) end
    end
    b.JoinButton:SetVisibility(3)
    b.JoinButton:SetIsEnabled(true)
end
local function show(s)
    local m,b=s.menu,s.b
    syncEnlistLang()
    s.native=m.PanelSwitcher:GetChildIndex(m.EnlistSwitcher)
    local inner=m.EnlistSwitcher:GetChildIndex(b)
    assert(s.native>=0 and inner>=0,"Native browser hierarchy not found")
    safe(function() b:CancelRefreshQueue() end)
    lock(b)
    if not s.items then
        s.list=b.ServerScrollBox
        assert(valid(s.list),"No ServerScrollBox")
        s.tree=s.list:GetOuter()
        s.buttonClass=StaticFindObject("/Script/UMG.Button")
        s.lib=StaticFindObject("/Script/UMG.Default__WidgetBlueprintLibrary")
        s.rowClass=b.SearchResultWidget
        if not valid(s.rowClass) then s.rowClass=StaticFindObject("/Game/Blueprints/Widgets/ServerBrowser/WGT_ServerListItem_V2.WGT_ServerListItem_V2_C") end
        s.pc=gs():GetPlayerController(m,0)
        assert(valid(s.lib) and valid(s.rowClass) and valid(s.pc),"Cannot create native list items")
        s.list:ClearChildren()
        s.items={};s.textures={}
        s.lang=enlistI18n.lang
        for _,row in ipairs(catalog) do addRow(s,row) end
        joinControls(s,b)
        selectRow(s,s.items[1])
    else
        refreshEnlistLang(s)
    end
    txt(b.ServerDetails_AlliesScore,"0");txt(b.ServerDetails_AxisScore,"0")
    txt(b.ServerFoundText,uiText("srvFmt"):format(#s.items))
    txt(b.ActiveFilterText,uiText("flt"))
    -- Present the already built Enlist view, not the online page's SetupOnOpened.
    m.EnlistSwitcher:SetActiveWidgetIndex(inner)
    m.PanelSwitcher:SetActiveWidgetIndex(s.native)
    b:SetVisibility(4)
    m.EnlistSwitcher:SetVisibility(4)
    safe(function()
        if valid(m.NavHeader) then
            m.NavHeader:SetVisibility(3)
            m.TitleSwitcher:SetActiveWidgetIndex(m.TitleSwitcher:GetChildIndex(m.PageTitleText))
            txt(m.PageTitleText,uiText("page"))
        end
    end)
    s.open=true;s.pressed=nil;s.check=0
    log("Native ServerScrollBox rows="..s.list:GetChildrenCount().." panel="..s.native.." lang="..enlistI18n.lang.." search UI disabled")
end
local function controls(s)
    if s.pressed then
        local hit=s.pressed
        if not hit.box:IsPressed() then
            s.pressed=nil
            if hit.box:IsHovered() then
                if hit.box==s.join then join(s) else selectRow(s,hit) end
            end
        end
    elseif s.join:IsPressed() then s.pressed={box=s.join}
    else
        for _,item in ipairs(s.items) do
            if item.box:IsPressed() then s.pressed=item;break end
        end
    end
end
-- Enlist may be opened by native menu restore, not only the navigation button.
-- Never call the stock Refresh/SetupOnOpened/JoinSelectedServer functions.
local function uiSame(a,b)
    if not valid(a) or not valid(b) then return false end
    if a==b then return true end
    local ok,equal=pcall(function()return a:GetFullName()==b:GetFullName()end)
    return ok and equal
end
local function resetRows(s)
    s.open=false;s.entered=false;s.pressed=nil;s.selected=nil
    s.list=nil;s.items=nil;s.textures=nil;s.tree=nil;s.pc=nil
end
local function removeLayer(s)
    if valid(s.layerRoot) then
        safe(function() s.layerRoot:SetVisibility(1);s.layerRoot:RemoveFromParent() end)
    end
    s.layerRoot=nil;s.join=nil;s.joinParent=nil
end
local function forceLocal(s,why)
    local b=s.b
    if valid(b.ServerScrollBox) and s.items and not uiSame(s.list,b.ServerScrollBox) then
        resetRows(s)
    end
    if not valid(b.ServerScrollBox) or not valid(b.JoinButton) or not valid(b.JoinButton:GetParent()) then return end
    local list=b.ServerScrollBox
    -- A reset can replace *all* rows, with exactly the same count. Count isn't ownership.
    if s.items then
        if #s.items~=#catalog then resetRows(s)
        else
            for _,row in ipairs(s.items) do
                if not valid(row.box) or not valid(row.view) then resetRows(s);break end
            end
        end
    end
    if s.items and (not valid(s.join) or not valid(s.layerRoot) or not uiSame(s.joinParent,b.JoinButton:GetParent())
        or not uiSame(s.layerRoot:GetParent(),s.joinParent)) then
        removeLayer(s)
        joinControls(s,b)
    end
    if not s.items and s.join then removeLayer(s) end
    list:SetVisibility(1)
    if not safe(show,s) then s.open=false;s.entered=false;return end
    local selected=s.selected
    if selected then s.selected=nil;selectRow(s,selected) end
    s.openedPage=s.menu.CurrentPage
    s.entered=true;s.training=false;s.cursor=1
    -- Rebind the local rows even when the online browser has completed a late refresh.
    if list:GetChildrenCount()~=#s.items or not uiSame(list:GetChildAt(0),s.items[1].box) or why=="replace" then
        list:ClearChildren()
        for _,item in ipairs(s.items) do list:AddChild(item.box) end
    end
    list:SetVisibility(0)
    log("Enlist local source="..why.." page="..tostring(s.openedPage).." rows="..list:GetChildrenCount())
end
local function tryDismissTitleSplash()
    for _,clsName in ipairs({"HLLSplashScreenDesktop","SplashScreenWidget_C","HLLUI_SplashScreen"}) do
        for _,w in ipairs(FindAllOf(clsName) or {}) do
            if valid(w) and w:IsInViewport() then
                pcall(function()
                    if w.OnAnyKeyPressed then w:OnAnyKeyPressed()
                    elseif w.SkipSplashScreen then w:SkipSplashScreen()
                    else w:SetVisibility(1) end
                end)
            end
        end
    end
end
local function startQuickTravel(target,reason)
    if not isValidMapTravelTarget(target) then return false end
    local gi=(session and valid(session.gi)) and session.gi or nil
    if not gi then
        for _,cand in ipairs(FindAllOf("ShooterGameInstance") or {}) do
            if valid(cand) and cand:IsA("/Script/HLL.ShooterGameInstance") then gi=cand;break end
        end
    end
    if not valid(gi) then return false end
    local prev=session
    local mmPath=(prev and prev.path)
        or (pcall(function() return str(gi:GetMainMenuMap()) end) and str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)"))
        or "/Game/Maps/MainMenu"
    local homeLeaf=(prev and prev.home) or mmPath:match("([^/]+)$"):lower()
    appendBotFixLog(("=== QUICK LAUNCH TRAVEL (%s) -> %s ==="):format(tostring(reason or "panel"),target))
    if prev and prev.active then safe(prepareSafeLeave,prev,tostring(reason or "quick travel")) end
    if state then state.busy=true end
    local nextLeaf=extractTravelLeaf(target)
    local g=gs()
    local curSt=valid(g) and g:GetGameState(gi) or nil
    local oldWorld=valid(curSt) and curSt:GetFullName() or ""
    local nextSession={
        gi=gi,
        home=homeLeaf,
        path=mmPath,
        round=true,
        explorer=false,
        listen=true,
        quickLaunch=true,
        expected=nextLeaf,
        isScenarioUrl=(target:find("?",1,true)~=nil),
        travelUrl=target,
        travelPending=true,
        travelFromWorld=oldWorld,
        travelStartedAt=(os and os.clock) and os.clock() or 0,
    }
    session=nextSession
    local delayMs=(prev and prev.active) and 400 or 250
    ExecuteInGameThreadWithDelay(15000,function()
        if session==nextSession and not nextSession.active then
            safe(track)
            if session==nextSession and not nextSession.active and valid(gi) and level(gi)==homeLeaf then
                session=nil
                quickLaunchArmed=false;quickLaunchSeenSince=nil
                if state then state.busy=false end
                log("QuickLaunch travel timeout while still on "..tostring(homeLeaf))
            end
        end
    end)
    ExecuteInGameThreadWithDelay(delayMs,function()
        if session~=nextSession or not valid(gi) then return end
        local g2=gs()
        local st2=valid(g2) and g2:GetGameState(gi) or nil
        if valid(st2) and prev and prev.active then
            pcall(function()
                local pa=st2.PlayerArray
                local n=pa:GetArrayNum()
                for i=n,1,-1 do
                    local q=pa[i]
                    if valid(q) and q.bIsABot==true then
                        local own=q:GetOwner()
                        if valid(own) and own:IsA("/Script/HLL.ShooterAIController") then
                            pcall(function() if valid(own:K2_GetPawn()) then own:UnPossess() end end)
                            pcall(function() own:SetLifeSpan(0.01) end)
                        end
                        pcall(function() q:K2_DestroyActor() end)
                    end
                end
            end)
            nextSession.travelFromWorld=st2:GetFullName()
        end
        nextSession.travelStartedAt=(os and os.clock) and os.clock() or 0
        nextSession.travelPending=false
        safe(indexAndPreloadCustomFactionAbilities,target)
        log("QuickLaunch StartListenServer map="..target.." expected="..nextLeaf)
        launchLocalMapTarget(gi,target)
    end)
    return true
end
local function tryConsumeQuickLaunch(gi)
    if quickLaunchArmed or autoTestArmed or (session and session.active) or not (io and io.open) then return false end
    if not valid(gi) or not gi:IsA("/Script/HLL.ShooterGameInstance") then return false end
    local g=gs()
    if not valid(g) or not valid(g:GetPlayerController(gi,0)) then return false end
    local cur=level(gi)
    if type(cur)~="string" or #cur==0 or cur=="none" or cur:find("transition",1,true) then return false end
    local mmPath=pcall(function() return str(gi:GetMainMenuMap()) end) and str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)") or "/Game/Maps/MainMenu"
    local mmLeaf=mmPath:match("([^/]+)$"):lower()
    local paths=botFixFileCandidates("quick_launch.txt")
    local raw,foundPath
    for _,pt in ipairs(paths) do
        local f=io.open(pt,"r")
        if f then raw=f:read("*l") or "";f:close();foundPath=pt;break end
    end
    if not foundPath then
        quickLaunchSeenSince=nil
        return false
    end
    pcall(tryDismissTitleSplash)
    if cur~=mmLeaf and not (state and valid(state.menu)) then return false end
    raw=raw:gsub("^\239\187\191","")
    local target=raw:match("^%s*(/Game/[%w_/%-]+[%?%w_=/%.%-]*)%s*$")
    if not target or not isValidMapTravelTarget(target) then
        if os and os.remove then pcall(os.remove,foundPath) end
        quickLaunchSeenSince=nil
        return false
    end
    quickLaunchSeenSince=quickLaunchSeenSince or os.clock()
    if os.clock()-quickLaunchSeenSince<0.35 then return false end
    quickLaunchArmed=true
    quickLaunchSeenSince=nil
    if os and os.remove then
        for _,pt in ipairs(paths) do pcall(os.remove,pt) end
    end
    return startQuickTravel(target,"quick_launch.txt")
end
local function tryConsumeAutoTest(gi)
    if autoTestArmed or (session and session.active) or not (io and io.open) then return false end
    if not valid(gi) or not gi:IsA("/Script/HLL.ShooterGameInstance") then return false end
    local g=gs()
    if not valid(g) or not valid(g:GetPlayerController(gi,0)) then return false end
    local cur=level(gi)
    if type(cur)~="string" or #cur==0 or cur=="none" or cur:find("transition",1,true) then return false end
    local mmPath=pcall(function() return str(gi:GetMainMenuMap()) end) and str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)") or "/Game/Maps/MainMenu"
    local mmLeaf=mmPath:match("([^/]+)$"):lower()
    if cur~=mmLeaf and not (state and valid(state.menu)) then return false end
    local paths=botFixFileCandidates("autotest_map.txt")
    local raw,foundPath
    for _,pt in ipairs(paths) do
        local f=io.open(pt,"r")
        if f then raw=f:read("*l") or "";f:close();foundPath=pt;break end
    end
    if not foundPath then return false end
    raw=raw:gsub("^\239\187\191","")
    local target=raw:match("^%s*(/Game/[%w_/%-]+[%?%w_=/%.%-]*)%s*$")
    if not target or not isValidMapTravelTarget(target) then
        if os and os.remove then pcall(os.remove,foundPath) end
        return false
    end
    autoTestSeenSince=autoTestSeenSince or os.clock()
    if os.clock()-autoTestSeenSince<2.0 then return false end
    autoTestArmed=true
    if os and os.remove then
        for _,pt in ipairs(paths) do pcall(os.remove,pt) end
    end
    if state then state.busy=true end
    session={gi=gi,home=cur,path=mmPath,round=true,explorer=false,
        listen=true,autoTest=true,expected=extractTravelLeaf(target),
        isScenarioUrl=(target:find("?",1,true)~=nil),travelUrl=target}
    ExecuteInGameThreadWithDelay(600,function()
        if valid(gi) then
            safe(indexAndPreloadCustomFactionAbilities,target)
            log("AutoTest StartListenServer map="..target.." fromLevel="..tostring(cur))
            launchLocalMapTarget(gi,target)
        end
    end)
    return true
end
local lanJoinDiagLast=""
local function tryConsumeLanJoin(gi)
    if lanJoinArmed or autoTestArmed or quickLaunchArmed or (session and (session.active or session.client)) or not (io and io.open) then return false end
    if not valid(gi) or not gi:IsA("/Script/HLL.ShooterGameInstance") then return false end
    local paths=botFixFileCandidates("lan_join.txt")
    local raw,foundPath
    for _,pt in ipairs(paths) do
        local f=io.open(pt,"r")
        if f then raw=f:read("*l") or "";f:close();foundPath=pt;break end
    end
    if not foundPath then
        lanJoinSeenSince=nil
        return false
    end
    local g=gs()
    local pc=valid(g) and g:GetPlayerController(gi,0) or nil
    local cur=level(gi)
    local mmPath=pcall(function() return str(gi:GetMainMenuMap()) end) and str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)") or "/Game/Maps/MainMenu"
    local mmLeaf=mmPath:match("([^/]+)$"):lower()
    local diagSig=tostring(cur).."|"..tostring(mmLeaf).."|"..tostring(valid(pc)).."|"..tostring(state and valid(state.menu) or false)
    if diagSig~=lanJoinDiagLast then
        lanJoinDiagLast=diagSig
        appendBotFixLog(("[LAN-CLIENT] Pending lan_join.txt level=%s mmLeaf=%s validPC=%s menu=%s path=%s"):format(
            tostring(cur),tostring(mmLeaf),tostring(valid(pc)),tostring(state and valid(state.menu) or false),tostring(foundPath)))
    end
    if not valid(pc) then return false end
    if type(cur)~="string" or #cur==0 or cur=="none" or cur:find("transition",1,true) then return false end
    pcall(tryDismissTitleSplash)
    raw=raw:gsub("^\239\187\191",""):gsub("^%s+",""):gsub("%s+$","")
    if #raw==0 then
        if os and os.remove then pcall(os.remove,foundPath) end
        lanJoinSeenSince=nil
        return false
    end
    lanJoinSeenSince=lanJoinSeenSince or os.clock()
    local settle=(state and valid(state.menu)) and 0.6 or 2.5
    if os.clock()-lanJoinSeenSince<settle then return false end
    lanJoinArmed=true
    lanJoinSeenSince=nil
    if os and os.remove then
        for _,pt in ipairs(paths) do pcall(os.remove,pt) end
    end
    local parts={}
    for seg in (raw.."|"):gmatch("(.-)|") do parts[#parts+1]=seg end
    local addr=parts[1] or ""
    local pw=parts[2] or ""
    local pname=parts[3] or ""
    if #pname==0 and os and os.getenv then
        local envName=os.getenv("HLL_OFFLINE_NAME")
        if type(envName)=="string" and #envName>0 then pname=envName end
    end
    local eosId=""
    if os and os.getenv then
        local envEos=os.getenv("HLL_OFFLINE_PUID")
        if type(envEos)=="string" and #envEos>=16 then eosId=envEos end
    end
    if #eosId==0 then
        local h=2166136261
        local seed=(#pname>0 and pname or "LanClient")..tostring(math.floor(os.clock()*1000))
        for i=1,#seed do h=((h*16777619)+seed:byte(i))%4294967296 end
        eosId=("0002%08x%08x%08x%04x"):format(h,(h*3+7)%4294967296,(h*11+31)%4294967296,(h%65535))
    end
    if not addr:find(":",1,true) then addr=addr..":7777" end
    local url=addr.."?EosId="..eosId
    if #pw>0 then url=url.."?Password="..pw end
    if #pname>0 then url=url.."?Name="..pname.."?T17DisplayName="..pname end
    if state then state.busy=true end
    local joinOpts="?EosId="..eosId..(#pw>0 and ("?Password="..pw) or "")..(#pname>0 and ("?Name="..pname.."?T17DisplayName="..pname) or "")
    session={gi=gi,home=cur,path=mmPath,round=false,explorer=false,listen=false,
        client=true,lanJoinUrl=url,lanJoinAddr=addr,lanJoinOpts=joinOpts,
        lanJoinAt=os.clock(),lanConnectedLogged=false,lanFallbackTried=false}
    ExecuteInGameThreadWithDelay(450,function()
        local pc2=valid(gi) and gs():GetPlayerController(gi,0) or nil
        if valid(pc2) then
            local okT,errT=pcall(function() pc2:ClientTravel(url,0,false,{A=0,B=0,C=0,D=0}) end)
            appendBotFixLog(("[LAN-CLIENT] ClientTravel(4-arg) url=%s ok=%s err=%s"):format(url,tostring(okT),tostring(errT)))
            if not okT then
                local okT3,errT3=pcall(function() pc2:ClientTravel(url,0,false) end)
                appendBotFixLog(("[LAN-CLIENT] ClientTravel(3-arg) url=%s ok=%s err=%s"):format(url,tostring(okT3),tostring(errT3)))
                if not okT3 then
                    local okO,errO=pcall(function() gs():OpenLevel(gi,FName(addr,1),true,session.lanJoinOpts or "") end)
                    appendBotFixLog(("[LAN-CLIENT] OpenLevel addr=%s opts=%s ok=%s err=%s"):format(addr,tostring(session.lanJoinOpts),tostring(okO),tostring(errO)))
                end
            end
        end
    end)
    return true
end
local function watchLanClient(x)
    if not x or not x.client or not valid(x.gi) then return end
    local cur=level(x.gi)
    if type(cur)~="string" or #cur==0 or cur=="none" or cur:find("transition",1,true) then return end
    local onMenu=(cur==x.home or cur=="mainmenu" or cur=="welcomescreen")
    if onMenu then
        if x.lanConnectedLogged then
            appendBotFixLog(("[LAN-CLIENT] Returned to menu (%s); resetting client session"):format(tostring(cur)))
            session=nil
            lanJoinArmed=false
            return
        end
        if not x.lanFallbackTried and (os.clock()-(x.lanJoinAt or 0))>8.0 then
            x.lanFallbackTried=true
            local okO,errO=pcall(function() gs():OpenLevel(x.gi,FName(x.lanJoinAddr or x.lanJoinUrl,1),true,x.lanJoinOpts or "") end)
            appendBotFixLog(("[LAN-CLIENT] Still on %s after 8s; OpenLevel(%s) ok=%s err=%s"):format(
                tostring(cur),tostring(x.lanJoinAddr),tostring(okO),tostring(errO)))
        end
        return
    end
    local g=gs()
    local st=valid(g) and g:GetGameState(x.gi) or nil
    local pc=valid(g) and g:GetPlayerController(x.gi,0) or nil
    if not valid(st) or not valid(pc) then return end
    local n=pcall(function() return st.PlayerArray:GetArrayNum() end) and st.PlayerArray:GetArrayNum() or 0
    local ps=pc.PlayerState
    local team=(valid(ps) and pcall(function() return ps.RepPlayerInfo.PlayerTeam end)) and ps.RepPlayerInfo.PlayerTeam or -1
    if not x.lanConnectedLogged then
        x.lanConnectedLogged=true
        appendBotFixLog(("[LAN-CLIENT] Connected to host! map=%s players=%d localTeam=%s url=%s"):format(
            tostring(cur),n,tostring(team),tostring(x.lanJoinUrl)))
    elseif x.lastClientTeam~=team then
        x.lastClientTeam=team
        appendBotFixLog(("[LAN-CLIENT] Team synced map=%s players=%d localTeam=%s"):format(
            tostring(cur),n,tostring(team)))
    end
end
local function tryConsumePvEHost(gi)
    if pveAutoHostArmed or lanJoinArmed or autoTestArmed or quickLaunchArmed or (session and (session.active or session.client)) then return false end
    local lf=readLanIniFlags()
    if not lf.pve then return false end
    if not valid(gi) or not gi:IsA("/Script/HLL.ShooterGameInstance") then return false end
    local g=gs()
    if not valid(g) or not valid(g:GetPlayerController(gi,0)) then return false end
    local cur=level(gi)
    if type(cur)~="string" or #cur==0 or cur=="none" or cur:find("transition",1,true) then return false end
    local mmPath=pcall(function() return str(gi:GetMainMenuMap()) end) and str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)") or "/Game/Maps/MainMenu"
    local mmLeaf=mmPath:match("([^/]+)$"):lower()
    pcall(tryDismissTitleSplash)
    if cur~=mmLeaf and not (state and valid(state.menu)) then return false end
    pveAutoHostArmed=true
    local target="/Game/Maps/carentan_warfare"
    if io and io.open then
        local d=findBotFixDir()
        if d then
            local f=io.open(d.."pve_map.txt","r")
            if f then
                local raw=(f:read("*l") or ""):gsub("^\239\187\191",""):match("^%s*(/Game/[%w_/]+)%s*$")
                f:close()
                if raw then target=raw end
            end
        end
    end
    if state then state.busy=true end
    session={gi=gi,home=cur,path=mmPath,round=true,explorer=false,
        listen=true,lanHost=true,pveServer=true,expected=target:match("([^/]+)$"):lower()}
    ExecuteInGameThreadWithDelay(650,function()
        if valid(gi) then
            safe(indexAndPreloadCustomFactionAbilities,target)
            appendBotFixLog(("[LAN-PVE] Auto-starting PvE ListenServer map=%s port=%d maxHumans=%d forceSameTeam=%d"):format(
                target,lf.port,lf.maxPlayers,lf.forceSameTeam))
            gi:StartListenServer(target)
        end
    end)
    return true
end
local function pollAutoTestTitleBypass()
    if session and (session.active or session.client) then
        quickLaunchArmed=false
        return
    end
    if autoTestArmed or quickLaunchArmed or lanJoinArmed or pveAutoHostArmed then return end
    for _,gi in ipairs(FindAllOf("ShooterGameInstance") or {}) do
        if valid(gi) then
            safe(discoverOfficialRetailMaps,gi,false)
            if tryConsumeLanJoin(gi) then return end
            if tryConsumeAutoTest(gi) then return end
            if tryConsumeQuickLaunch(gi) then return end
            if tryConsumePvEHost(gi) then return end
        end
    end
end
local function attach()
    for _,m in ipairs(FindAllOf("MainMenuWidget_V2_C") or {}) do
        if valid(m) and m:IsInViewport() then
            local nav=m.MainMenuVerticalNavigationScreen
            if valid(nav) and valid(nav.EnlistButton) and valid(nav.BasicTrainingButton) and valid(m.Browser) then
                local gate=nav.BasicTrainingButton.PageToGoTo
                if gate~=9 then return end
                local original=nav.EnlistButton.PageToGoTo
                if type(original)~="number" or original<=0 or original==gate then original=1 end
                nav.EnlistButton.PageToGoTo=gate
                state={menu=m,nav=nav,gate=gate,b=m.Browser,enlistPage=original}
                log("Ready: native browser, offline gate; enlist="..original.." page="..tostring(m.CurrentPage))
                safe(function()
                    local gi=gs():GetGameInstance(m)
                    safe(discoverOfficialRetailMaps,gi,false)
                    if not tryConsumeLanJoin(gi) and not tryConsumeAutoTest(gi) and not tryConsumeQuickLaunch(gi) then
                        tryConsumePvEHost(gi)
                    end
                end)
                return state
            end
        end
    end
end
local function ownedRows(s,full)
    local list=s.list
    if not s.items or not uiSame(list,s.b.ServerScrollBox) or list:GetChildrenCount()~=#s.items then return false end
    if not valid(s.join) or not valid(s.layerRoot) or not uiSame(s.joinParent,s.b.JoinButton:GetParent())
        or not uiSame(s.layerRoot:GetParent(),s.joinParent) then return false end
    local i=s.cursor or 1
    if full then
        for j,item in ipairs(s.items) do
            if not uiSame(list:GetChildAt(j-1),item.box) or not valid(item.view) then return false end
        end
    else
        if not uiSame(list:GetChildAt(0),s.items[1].box) or not uiSame(list:GetChildAt(i-1),s.items[i].box) then return false end
    end
    s.cursor=i%#s.items+1
    return true
end
local function restoredPanel(m,b)
    -- Some UI restores set the visible widgets first while CurrentPage is home.
    local outer=m.PanelSwitcher
    local inner=m.EnlistSwitcher
    if not valid(outer) or not valid(inner) or not b:IsVisible() then return false end
    local oi,ii=outer:GetChildIndex(inner),inner:GetChildIndex(b)
    return oi>=0 and ii>=0 and outer:GetActiveWidgetIndex()==oi and inner:GetActiveWidgetIndex()==ii
end
local function updateEnlist(due)
    local s=state
    if s and (not valid(s.menu) or not s.menu:IsInViewport()) then state=nil;s=nil end
    if session and session.active then return end
    if s and (not uiSame(s.menu.Browser,s.b) or not uiSame(s.menu.MainMenuVerticalNavigationScreen,s.nav)) then
        removeLayer(s);state=nil;s=nil;due=true
    end
    if not s then if due then s=attach() end;if not s then return end end
    local m,nav,b=s.menu,s.nav,s.b
    if not valid(nav.EnlistButton) or not valid(nav.BasicTrainingButton) then return end
    if nav.EnlistButton.PageToGoTo~=s.gate then nav.EnlistButton.PageToGoTo=s.gate end
    if s.busy then return end
    local page=m.CurrentPage
    local viaNative=page==s.enlistPage
    if not viaNative and page~=s.gate and not s.training and (s.fromReturn or s.restoredPage==page or b.bRefreshQueued or b.bSearchButtonPressed
        or (valid(b.ServerScrollBox) and b.ServerScrollBox:GetChildrenCount()>0 and not s.items)) and restoredPanel(m,b) then
        viaNative=true;s.restoredPage=page
    elseif page~=s.restoredPage or not viaNative then s.restoredPage=nil end
    if not viaNative and page~=s.gate then
        s.open=false;s.entered=false;s.pressed=nil;s.openedPage=nil
        if nav.EnlistButton:IsHovered() then s.training=false
        elseif nav.BasicTrainingButton:IsHovered() then s.training=true end
        return
    end
    if not viaNative and s.training and not s.open then
        s.entered=true;s.pressed=nil
        -- Training has its own native screen. An explicit Enlist press may
        -- happen without changing page because the button uses training's gate.
        if nav.EnlistButton:IsHovered() then
            local can,pressed=pcall(function() return nav.EnlistButton:IsPressed() end)
            if can and pressed then s.training=false;s.entered=false end
        end
        return
    end
    if not s.open or s.openedPage~=page or s.fromReturn then
        local why=viaNative and "native-return" or (s.fromReturn and "reopen" or "button")
        s.fromReturn=nil
        forceLocal(s,why)
        return
    end
    if not valid(b.JoinButton) or not valid(b.ServerScrollBox) then return end
    if b.bRefreshQueued or b.bSearchButtonPressed then
        safe(function() b:CancelRefreshQueue() end)
        b.bRefreshQueued=false;b.bSearchButtonPressed=false
        due=true
    end
    if not ownedRows(s,due) then
        s.pressed=nil;s.open=false
        forceLocal(s,"replace")
        return
    end
    if due then
        lock(b)
        if viaNative and m.PanelSwitcher:GetActiveWidgetIndex()~=s.native then
            forceLocal(s,"return-panel");return
        end
        refreshEnlistLang(s)
        txt(b.ServerFoundText,uiText("srvFmt"):format(#s.items))
        txt(b.ActiveFilterText,uiText("flt"))
    end
    controls(s)
end


-- Mod-launched, single-player rounds only. Keep scalars, never a pawn across polls.
local function gearStatus(q,message)
    if q.last~=message then
        q.last=message
        log("Gear "..message.." restart="..tostring(q.restart))
    end
end
-- Weapon audio pools hold nullable UAudioComponent references. The engine creates
-- each component lazily on the first shot, but it indexes the slot BEFORE testing
-- the reference. Grow a reflected TArray sequentially; don't replace live entries.
local function growAudio(array,want)
    local n=array:GetArrayNum()
    if n<0 or n>255 then error("invalid weapon audio length") end
    for i=n+1,want do
        array[i]=nil
        if array:GetArrayNum()~=i then error("audio slot allocation not confirmed") end
    end
    return n,array:GetArrayNum()
end
local shotAudioLog={n=0,mg=0}
local function weaponAudio(w,route,write)
    local mode=w.FireSoundMode
    local single,tpp,fpp=w.MaxSingleFireSounds,w.MaxTPPTails,w.MaxFPPTails
    local function byte(v) return type(v)=="number" and v>=0 and v<=255 and v%1==0 end
    if not byte(mode) or not byte(single) or not byte(tpp) or not byte(fpp) then
        error("weapon has no valid audio profile: "..w:GetFName():ToString())
    end
    local sounds,tails=w.MuzzleAudio,w.MuzzleAudioTails
    local a,b=sounds:GetArrayNum(),tails:GetArrayNum()
    local wanted=mode==0 and math.max(1,single) or (mode==2 and 2 or 1)
    local decay=math.max(1,tpp,fpp)
    local aa,bb=a,b
    if write then
        a,aa=growAudio(sounds,wanted)
        b,bb=growAudio(tails,decay)
        if aa<wanted or bb<decay then error("incomplete audio pools") end
    end
    shotAudioLog.n=shotAudioLog.n+1
    local logMg=mode==2 and shotAudioLog.mg<2
    if logMg then shotAudioLog.mg=shotAudioLog.mg+1 end
    if shotAudioLog.n<=5 or logMg then
        log("ShotAudio "..route.." weapon="..w:GetFName():ToString().." mode="..mode
            .." main="..a.."->"..aa.." tails="..b.."->"..bb.." wanted="..wanted.."/"..decay)
    end
end
local function prepareShotAudio(q,pawn,held)
    local key=held:GetFullName()
    local inv=pawn.Inventory
    local n=inv:GetArrayNum()
    if q.audio==key and q.items==n then return true end
    if n<1 or n>128 then return false end
    weaponAudio(held,"held",true)
    for i=1,n do
        local item=inv[i]
        if valid(item) and item:IsA("/Script/HLL.ShooterWeapon") and item:GetFullName()~=key then
            weaponAudio(item,"inventory",true)
        end
    end
    q.audio=key;q.items=n
    return true
end

local function gearCheck(x,pawn,ps,restart,age)
    local name=pawn:GetFullName()
    local q=x.gear
    if not q or q.restart~=restart or q.name~=name then
        q={name=name,restart=restart}
        x.gear=q
        log("Gear start team="..tostring(ps.RepPlayerInfo.PlayerTeam)
            .." role="..tostring(ps:GetPlayerRole()).." kit="..tostring(ps:GetLoadoutID()))
    end
    if q.stopped then x.poll=24;return false end
    if age>=4 then
        q.stopped=true
        log("Gear timeout: "..tostring(q.last).."; leaving native panel alone")
        x.poll=24
        return false
    end
    if not pawn:IsA("/Script/HLL.ShooterCharacter") then
        gearStatus(q,"waiting for infantry");return false
    end
    local count=pawn:GetInventoryCount()
    local held=pawn.CurrentWeapon
    local slot=pawn.LastEquippedSlot
    local prefix="inventory="..tostring(count).." slot="..tostring(slot)
    if count<1 then gearStatus(q,prefix.." waiting for inventory");return false end
    if not valid(held) then
        gearStatus(q,prefix.." held=none")
        -- Let normal equip finish first. Reuse the character's own last slot only.
        if age>=0.25 and not q.equip and type(slot)=="number" and slot>=0 and slot<255
            and pawn:CanChangeWeapon() then
            q.equip=true
            log("Gear native EquipSlot slot="..slot)
            pawn:EquipSlot(slot,false,false)
        end
        return false
    end
    local weapon=pawn:GetWeapon()
    if not valid(weapon) or weapon:GetFullName()~=held:GetFullName() then
        gearStatus(q,prefix.." waiting for matching weapon");return false
    end
    prefix=prefix.." held="..held:GetFName():ToString()
    local arm,gun=pawn.Mesh_1P,held.Mesh_1P
    if not valid(arm) or not valid(arm.SkeletalMesh) or not valid(gun) or not valid(gun.SkeletalMesh) then
        gearStatus(q,prefix.." waiting for meshes");return false
    end
    local parent=gun:GetAttachParent()
    local attached=valid(parent) and parent:GetFullName()==arm:GetFullName() or false
    local anim=valid(arm:GetAnimInstance()) or false
    local visible=gun:IsVisible() and not gun.bHiddenInGame
    local mode=arm:GetAnimationMode()
    local status=prefix.." attached="..tostring(attached).." visible="..tostring(visible)
        .." fpp="..tostring(anim).." mode="..tostring(mode)
    if not attached then gearStatus(q,status);return false end
    -- Only the verified arms blueprint, once, before releasing the screen.
    -- Never rewrite weapon pointers, body animations or a running animation.
    if not anim and mode==2 and not q.arm and age>=0.10 and valid(arm.AnimClass)
        and arm.AnimClass:GetFName():ToString()=="ABP_Rifleman_FPP_V2_C"
        and not arm.bPauseAnims and not arm.bNoSkeletonUpdate and pawn:IsFirstPerson() then
        q.arm=true
        gearStatus(q,status.." init configured FPP")
        arm:SetAnimationMode(0)
        return false
    end
    if not anim or not visible then gearStatus(q,status);return false end
    if not prepareShotAudio(q,pawn,held) then
        gearStatus(q,prefix.." waiting for weapon inventory");return false
    end
    gearStatus(q,"ready "..status)
    return true
end


-- Resolve the actual cooked enum at runtime. Do not infer IDs from UI order.
local roleGroups={
    {"Rifleman","Assault","AutomaticRifleman","Medic","Support","HeavyMachineGunner","AntiTank","Engineer","Officer"},
    {"TankCommander","Crewman","ArtilleryObserver","ArtillerySupport","ArtilleryEngineer","Spotter","Sniper","ArmyCommander"}
}
local function roleValue(key)
    local enum=StaticFindObject("/Script/HLL.EPlayerRole")
    if not valid(enum) then return end
    local id
    enum:ForEachName(function(n,v)
        if str(n):match("([^:]+)$")==key and type(v)=="number" and v>=0 then
            id=v;return true
        end
    end)
    return id
end
local updateHullCompass=(function()
-- Included in HLLoffline_start's existing 33 ms game-thread callback.
-- Angles clockwise from the view. Never set any seat, weapon or camera property.
local panel, skip, registered = nil, 0, false
local turretClass = "/Script/HLL.TurretControllerComponent2"
local function log(s) appendBotFixLog("[SOLO-COMPASS] "..s) end
local function try(f, ...)
    local ok, v = pcall(f, ...)
    if ok then return v end
end
local function valid(o) return o and o:IsValid() end
local function same(a,b)
    return valid(a) and valid(b) and a:GetAddress() == b:GetAddress()
end
local function field(o,k) return o[k] end
local function wrap(a) return (a+180)%360-180 end
local function angle(a) return type(a)=="number" and math.abs(a)<=3600 end
local function vec(x,y) return {X=x,Y=y} end
local function col(r,g,b,a) return {R=r,G=g,B=b,A=a or 1} end
local function gray(v,a) return col(v,v,v,a) end
local ink, steel, white = gray(.007), gray(.32), gray(1)

local function canvasOf(hud)
    local root = try(function() return hud.WidgetTree.RootWidget end)
    if valid(root) and root:IsA("/Script/UMG.CanvasPanel") then return root end
    local node = try(field,hud,"WorldWidgetPanel")
    local canvas
    for i=1,12 do
        if not valid(node) then break end
        if node:IsA("/Script/UMG.CanvasPanel") then canvas=node end
        node=node:GetParent()
    end
    return canvas
end

local function draw(s,canvas)
    local tree = canvas:GetOuter()
    local image = StaticFindObject("/Script/UMG.Image")
    local layer = StaticFindObject("/Script/UMG.CanvasPanel")
    local function add(parent,cls,x,y,w,h)
        local o=StaticConstructObject(cls,tree)
        o:SetVisibility(3) -- HitTestInvisible, including all children
        local slot=parent:AddChildToCanvas(o)
        slot:SetAlignment(vec(.5,.5))
        slot:SetSize(vec(w,h))
        slot:SetPosition(vec(x,y))
        return o,slot
    end
    -- Construct off the HUD, then attach the completed dial in a single step.
    local dial=StaticConstructObject(layer,tree)
    s.dial=dial
    dial:SetVisibility(3)
    local function rect(parent,x,y,w,h,color,deg)
        local o=add(parent,image,72+x,72+y,w,h)
        o:SetColorAndOpacity(color)
        if deg then o:SetRenderTransformAngle(deg) end
    end
    -- Optional 1:1 transparent layers, centered on the turret ring. Only import at mount.
    local function load(parent,key)
        local dir=findBotFixDir()
        if not dir or not io or not io.open then return false end
        local path=dir.."SoloCompass/"..key..".png"
        local f=io.open(path,"rb")
        if not f then return false end
        f:close()
        local krl=StaticFindObject("/Script/Engine.Default__KismetRenderingLibrary")
        local tex=krl:ImportFileAsTexture2D(s.vehicle,path)
        if not valid(tex) then return false end
        local img=add(parent,image,72,72,144,144)
        local ok=pcall(function()
            img:SetBrushFromTexture(tex,false)
            img:SetColorAndOpacity(col(1,1,1))
        end)
        if not ok then img:RemoveFromParent() end
        return ok
    end
    local function skin(parent,key)
        local ok,applied=pcall(load,parent,key)
        if not ok then log(key.." texture failed: "..tostring(applied)) end
        if ok and applied then log("texture "..key);return true end
        return false
    end
    if not skin(dial,"dial") then
        local bg=gray(.002,.80)
        for _,b in ipairs({{0,132,44},{26,124,8},{34,116,8},{41,106,6},{47,96,6},
            {52,84,4},{56,74,4},{60,62,4},{64,44,4}}) do
            rect(dial,0,b[1],b[2],b[3],bg)
            if b[1]>0 then rect(dial,0,-b[1],b[2],b[3],bg) end
        end
        for i=0,35 do
            local a=math.rad(i*10)
            local major=i%9==0
            rect(dial,math.sin(a)*59,-math.cos(a)*59,major and 3 or 1.5,
                 major and 9 or (i%3==0 and 6 or 3),major and white or steel,i*10)
        end
    end
    local hull=add(dial,layer,72,72,144,144)
    s.hull=hull
    if skin(hull,"hull") then
        -- Shared across all tank models. The nose inherits hull yaw, never turret yaw.
        if not skin(hull,"nose") then
            for _,side in ipairs({-1,1}) do
                rect(hull,side*4.6,-55.5,11,4,ink,side*32)
                rect(hull,side*4.6,-55.5,10,2.5,white,side*32)
            end
        end
    else
        for _,side in ipairs({-1,1}) do
            rect(hull,side*18,0,10,57,ink)
            rect(hull,side*18,0,7,54,white)
            for y=-18,18,9 do rect(hull,side*18,y,7,2,steel) end
            rect(hull,side*8,-37,21,7,ink,side*32)
        end
        for _,side in ipairs({-1,1}) do rect(hull,side*8,-37,20,4,white,side*32) end
        rect(hull,0,0,26,59,white)
        rect(hull,0,0,22,54,steel)
        rect(hull,0,-23,20,5,white)
        for y=17,24,3 do rect(hull,0,y,17,2,ink) end
    end
    local gun=add(dial,layer,72,72,144,144)
    s.gun=gun
    if not skin(gun,"gun") then
        rect(gun,0,-27,8,49,ink)
        rect(gun,0,-27,4,47,white)
        rect(gun,0,-48,9,6,white)
        rect(gun,0,0,22,22,ink,45)
        rect(gun,0,0,17,17,white,45)
        rect(gun,0,0,10,10,ink,45)
    end
    local sight=add(dial,layer,72,72,144,144)
    if not skin(sight,"sight") then
        -- Fixed sight notch, hull nose, and muzzle occupy separate radii even at zero yaw.
        rect(sight,0,-61,6,14,ink)
        rect(sight,0,-61,3,14,white)
        rect(sight,-7,-64,8,3,white,35)
        rect(sight,7,-64,8,3,white,-35)
    end
    local slot=canvas:AddChildToCanvas(dial)
    slot:SetAnchors({Minimum=vec(.5,1),Maximum=vec(.5,1)})
    slot:SetAlignment(vec(.5,.5))
    slot:SetSize(vec(144,144))
    slot:SetPosition(vec(-284,-154))
    slot:SetZOrder(30)
end

local function clear(travelling)
    local s=panel
    panel=nil
    if s and not travelling then
        try(function() if valid(s.dial) then s.dial:RemoveFromParent() end end)
    end
end

local function vehicle(b)
    local p=b.pc:K2_GetPawn()
    if not valid(p) then return end
    local v=b.soloLastVeh
    if valid(v) then
        local cmd=v.CommanderSeat
        if valid(cmd) and (same(p,cmd) or same(p,cmd.CurrentOccupant) or same(p,v)) then return v end
    end
    -- Possession may be the seat itself or the seated character.
    local seat=p:IsA("/Script/HLL.HLLSeat") and p or try(function() return p:GetCurrentSeat() end)
    if not valid(seat) then return end
    v=seat:GetSeatOwner()
    if valid(v) and same(v.CommanderSeat,seat) then return v end
end

local function resolve(v)
    local cls=StaticFindObject(turretClass)
    if not valid(cls) then return nil,"turret class unavailable" end
    local t
    for _,k in ipairs({"TurretControllerComponent2","TurretController2","TurretControllerComponent","TurretController"}) do
        local comp=try(field,v,k)
        if valid(comp) and comp:IsA(cls) then t=comp;break end
    end
    if not t then
        local all=try(function() return v:K2_GetComponentsByClass(cls) end)
               or try(function() return v:GetComponentsByClass(cls) end)
        if all and all:GetArrayNum()>1 then return nil,"ambiguous turret controllers" end
        t=v:GetComponentByClass(cls)
    end
    if not valid(t) or not t:IsA(cls) or not same(t:GetOwner(),v) then return nil,"no turret on local vehicle" end
    if not registered then
        -- Same *current* local yaw used by HLLBotFix/src/tank_platform.cpp
        -- ReadTurretLocalAngles. Never substitute the requested aim angle.
        RegisterCustomProperty({Name="SoloCompassLocalYaw103",Type=PropertyTypes.FloatProperty,
            BelongsToClass=turretClass,OffsetInternal=0xF0})
        registered=true
    end
    return t
end

local function gunYaw(s,v)
    if not valid(s.turret) then
        if s.retry and s.retry>0 then s.retry=s.retry-1;return end
        s.retry=90
        local ok,t,why=pcall(resolve,v)
        if not ok or not t then
            if not s.warned then log("gun hidden: "..tostring(ok and why or t));s.warned=true end
            return
        end
        s.turret=t
    end
    local a=try(field,s.turret,"SoloCompassLocalYaw103")
    if angle(a) and math.abs(a)<=360.01 then return a end
    if not s.warned then log("gun hidden: invalid turret yaw");s.warned=true end
end

local updateAmmo=(function()
-- Inside updateHullCompass. Reads the gunner's two weapons, never the driver MG.
local seatClass="/Script/HLL.HLLSeat"
local armour="/Script/HLL.HLLArmourWeapon"
local projectile,howitzer,ballistic=armour.."_Projectile",armour.."_MountedHowitzer",armour.."_Ballistic"
local bound={}
local function note(text) appendBotFixLog("[SOLO-AMMO] "..text) end
local function isa(o,class)
    return valid(o) and o:IsA(class)
end
-- HLLBotFix tank_platform.cpp: InspectTankSeats, ReadWeaponState,
-- ResolveWeaponAmmoIds and FAmmoSourceContainer.CurrentAmmo. Read-only aliases
-- scoped to their owning classes. Lua TArrays are 1-based, ammo IDs are 0-based.
local function prop(o,class,key,offset,inner)
    if not isa(o,class) then return end
    local name="Solo104HUD_"..key
    if not bound[name] then
        local info={Name=name,BelongsToClass=class,OffsetInternal=offset,
            Type=inner and PropertyTypes.ArrayProperty or PropertyTypes.Int8Property}
        -- UE4SS 30afe5ff parses "ArrayProperty" (the bundled type hint differs).
        if inner then info.ArrayProperty={Type=PropertyTypes[inner]} end
        RegisterCustomProperty(info)
        bound[name]=true
    end
    return o[name]
end
local function size(arr,limit)
    if not arr then return 0 end
    local n=arr:GetArrayNum()
    if n<1 or n>limit or n>arr:GetArrayMax() then return 0 end
    return n
end
local function lookup(v)
    local seat=v.GunnerSeat
    local list=try(field,seat,"OwnedWeapons")
    if not list or not try(size,list,16) then list=prop(seat,seatClass,"GunnerWeapons",0x990,"ObjectProperty") end
    local cannon,mg,mounted
    for i=1,size(list,16) do
        local w=list[i]
        if not cannon and isa(w,howitzer) then cannon=w;mounted=true
        elseif not cannon and isa(w,projectile) then cannon=w
        elseif not mg and isa(w,ballistic) then mg=w end
    end
    return cannon,mg,mounted
end
local function classify(name)
    local n=name:upper()
    if n=="BP_SPA_PETARD_C" then return "BigEgg" end
    if n:find("SMOKE") or n:find("_SMK") then return "SMK" end
    if n:find("LUCHSSHELL") then return "20mm" end
    if n:find("HEAT") then return "HEAT" end
    if n:find("APHE") or n:find("AP_") or n:find("APSHELL") or n:find("_AP")
        or n:find("HVAP") or n:find("SABOT") or n:find("CHURCHILLMKVIIP_SHELL") then return "AP" end
    if n:find("HE_") or n:find("HESHELL") or n:find("HIGHEXPLOSIVE")
        or n=="BP_SPA_SHELL_C" then return "HE" end
end
local function rounds(w,mounted)
    if mounted then return prop(w,howitzer,"HowitzerRounds",0x630,"ObjectProperty") end
    return prop(w,projectile,"GunRounds",0x5F8,"ObjectProperty")
end
local function shellName(arr,id)
    local obj=arr[id+1]
    if valid(obj) then return obj:GetFName():ToString() end
end
local function shellLabel(a,id,name)
    local label=name and classify(name)
    if not label then
        local model=a.model:lower()
        if model:find("luchs") then label="20mm"
        -- The British and Canadian AVRE both have Petard in slot 1.
        elseif not name and id==0 and (model:match("^bp_churchill_avre_c_?%d*$")
            or model:match("^bp_churchill_avre_can_c_?%d*$")) then label="BigEgg"
        elseif a.mounted then label=({[0]="HE","SMK","AP"})[id]
        else label=({[0]="AP","HE","SMK"})[id] end
        label=label or ("#"..(id+1))
        note(("slot fallback vehicle=%s id=%d class=%s label=%s"):format(a.model,id,tostring(name),label))
    end
    return label
end
local function byte(w,key,offset)
    local n=prop(w,armour,key,offset)
    if type(n)=="number" then return n & 255 end
end
local function reserve(counts,id)
    local n=counts[id+1]
    if type(n)=="number" and n>=0 and n<=99999 then return n end
end

-- Use gunner slot IDs throughout, including zero-stock slots. Do not sort by
-- label, quantity or selected round. Some howitzers have AP on key 3.
local function slots(a,n,id)
    local arr=try(rounds,a.cannon,a.mounted)
    local total=try(size,arr,8) or 0
    local result,description={},{}
    local count=n>0 and n or total
    for i=1,count do
        local name
        if i<=total then name=try(shellName,arr,i-1) end
        if name or total==0 or i==id+1 or i>total then
            local label=shellLabel(a,i-1,name)
            result[#result+1]={id=i-1,label=label}
            description[#description+1]=i.."="..label
        end
    end
    if count==0 and id>=0 then result[1]={id=id,label=shellLabel(a,id)} end
    note("gunner slots "..table.concat(description," "))
    return result
end

local neutral, muted, mgText = gray(.625), gray(.39), gray(.835)
local function tint(t,color)
    t:SetColorAndOpacity({SpecifiedColor=color,ColorUseRule=0})
end

-- Times are estimates, never a reason to signal a chambered shell. Keep the
-- last clean measurement for each weapon class and ammo slot across seat changes.
local durations={}
local function plausible(t) return type(t)=="number" and t>=.35 and t<=90 end
local function configuredTime(w,id)
    local t=try(field,w,"MinLoadTime")
    if plausible(t) then return t end
    for _,key in ipairs({"AmmoSourceContainer","AmmoManager","AmmoSource"}) do
        local container=try(field,w,key)
        if container then
            local value=try(function() return container.AmmoSources[id+1].MinLoadTime end)
            if plausible(value) then return value end
        end
    end
end
local function clock(b) return b.game:GetTimeSeconds(b.pc) end
local function hideMeter(m)
    if m.on then
        m.fill:SetVisibility(1);m.track:SetVisibility(1)
        m.on=false
    end
end
local function meter(m,elapsed,total,unloading)
    local x,width=10,146
    if total then
        width=math.max(2,math.floor(146*math.min(.97,elapsed/total)+.5))
    else
        -- Indeterminate sweep while timing the first cycle or unloading.
        width=26
        local fraction=(elapsed%1.4)/1.4
        x=x+math.floor((unloading and 1-fraction or fraction)*120)
    end
    if m.width~=width then m.slot:SetSize(vec(width,3));m.width=width end
    if m.x~=x then m.slot:SetPosition(vec(x,m.y));m.x=x end
    if not m.on then
        m.track:SetVisibility(3);m.fill:SetVisibility(3)
        m.on=true
    end
end
local function reload(m,w,id,flags,loaded,now,continuous)
    local phase=flags and (flags & 3)
    local state=m.state
    if not phase or not now or not w then
        m.state=nil;m.observed=false;hideMeter(m);return
    end
    if phase==0 then
        if state and state.timed and continuous and loaded and loaded>0 then
            local elapsed=now-state.start
            local ref=state.total
            if plausible(elapsed) and (not ref or (elapsed>=ref*.65 and elapsed<=ref*1.4)) then
                durations[state.key]=elapsed
                note(("reload complete %s %.2fs"):format(state.key,elapsed))
            else
                note(("reload sample ignored %s %.2fs"):format(state.key,elapsed))
            end
        end
        m.state=nil;m.observed=true;hideMeter(m);return
    end
    if not state or state.phase~=phase or now<state.start then
        local name=w:GetFName():ToString():gsub("_%d+$","")
        local key=name.."/"..id
        local total
        if phase==1 then
            total=durations[key] or (m.label=="BigEgg" and 16) or configuredTime(w,id)
        end
        state={key=key,phase=phase,start=now,total=total,
               timed=phase==1 and continuous and m.observed}
        m.state=state
        note(("reload start %s phase=%d estimate=%s"):format(key,phase,total and ("%.2f"):format(total) or "sweep"))
    elseif not continuous then
        state.timed=false
    end
    m.observed=true
    meter(m,now-state.start,state.total,phase~=1)
end

local function mount(a,dial,entries)
    if a.panel then a.panel:RemoveFromParent() end
    local tree=dial:GetOuter()
    local function add(parent,kind,x,y,w,h)
        local o=StaticConstructObject(StaticFindObject("/Script/UMG."..kind),tree)
        o:SetVisibility(3)
        local slot=parent:AddChildToCanvas(o)
        slot:SetPosition(vec(x,y))
        slot:SetSize(vec(w,h))
        return o,slot
    end
    local height=(#entries+1)*34
    local panel=add(dial,"CanvasPanel",-176,72-height/2,166,height)
    a.panel=panel
    a.last={};a.rows={};a.time=nil
    local function box(x,y,w,h,tint)
        local o=add(panel,"Image",x,y,w,h)
        o:SetColorAndOpacity(tint)
        return o
    end
    local function newMeter(y,label)
        local m={y=y,label=label}
        m.track=add(panel,"Image",10,y,146,3)
        m.fill,m.slot=add(panel,"Image",10,y,2,3)
        m.track:SetColorAndOpacity(gray(1,.23))
        m.fill:SetColorAndOpacity(white)
        m.on=true;hideMeter(m)
        return m
    end
    box(0,0,166,height,gray(.001,.78))
    local function text(x,y,w,right,tint)
        local t=add(panel,"TextBlock",x,y,w,29)
        t:SetJustification(right and 2 or 0)
        t:SetColorAndOpacity({SpecifiedColor=tint,ColorUseRule=0})
        try(function() local f=t.Font;f.Size=14;t:SetFont(f) end)
        return t
    end
    for i,entry in ipairs(entries) do
        local y=(i-1)*34
        local row={id=entry.id,label=entry.label}
        row.band=box(0,y,166,34,gray(1,.17))
        row.bar=box(0,y+3,3,28,white)
        row.key=text(11,y+4,20,false,muted)
        row.key:SetText(FText(tostring(entry.id+1)))
        local egg=entry.label=="BigEgg"
        row.kind=text(egg and 30 or 36,y+4,egg and 71 or 59,false,neutral)
        row.kind:SetText(FText(entry.label))
        row.amount=text(egg and 103 or 92,y+4,egg and 53 or 64,true,neutral)
        row.meter=newMeter(y+30,entry.label)
        a.rows[i]=row
    end
    local y=#entries*34
    if y>0 then box(9,y,148,1,gray(1,.32)) end
    box(0,y+4,3,26,gray(1,.45))
    a.coax=text(36,y+4,56,false,mgText)
    a.belt=text(94,y+4,62,true,mgText)
    a.coax:SetText(FText("MG"))
    a.mgMeter=newMeter(y+30,"MG")
end
local function write(a,key,value)
    if a.last[key]~=value then
        a[key]:SetText(FText(value))
        a.last[key]=value
    end
end
local function show(n) return n~=nil and tostring(n) or "--" end
local function setRow(row,active,loaded,stock)
    local changed=row.active~=active or row.loaded~=loaded or row.stock~=stock
    if not changed then return false end
    row.loaded,row.stock=loaded,stock
    if row.active~=active then
        row.band:SetVisibility(active and 3 or 1)
        row.bar:SetVisibility(active and 3 or 1)
        tint(row.key,active and white or muted)
        tint(row.kind,active and white or neutral)
        tint(row.amount,active and white or neutral)
        row.active=active
    end
    local value=show(loaded).."/"..show(stock)
    if value~=row.value then row.amount:SetText(FText(value));row.value=value end
    return true
end
local function update(s,a,b)
    if a.wait>0 then a.wait=a.wait-1;return end
    a.wait=2 -- ~10 Hz, independent of the compass angle refresh
    local cannon,mg,mounted=lookup(s.vehicle)
    if not cannon and not mg then
        if a.panel then a.panel:SetVisibility(1) end
        if not a.waiting then note("waiting for GunnerSeat.OwnedWeapons on "..a.model);a.waiting=true end
        a.wait=29;return
    end
    local changed=a.waiting or (cannon and not same(cannon,a.cannon)) or (mg and not same(mg,a.mg))
        or (not cannon and a.cannon) or (not mg and a.mg)
    if changed then
        a.cannon,a.mg,a.mounted=cannon,mg,mounted
        a.waiting,a.id,a.active=false,nil,nil
        note(("vehicle=%s cannon=%s coax=%s"):format(a.model,
            cannon and cannon:GetFName():ToString() or "-",mg and mg:GetFName():ToString() or "-"))
    end
    local id,clip,flags,counts,belt,mgFlags
    if cannon then
        id=try(byte,cannon,"AmmoId",0x278)
        if id and id>=8 then id=nil end
        clip=try(byte,cannon,"Clip",0x279)
        flags=try(byte,cannon,"LoadFlags",0x27A)
        counts=try(prop,cannon,armour,"Reserve",0x280,"IntProperty")
    end
    if mg then
        belt=try(byte,mg,"Clip",0x279)
        mgFlags=try(byte,mg,"LoadFlags",0x27A)
    end
    local n=try(size,counts,8) or 0
    if changed or not a.panel or a.n~=n or (n==0 and a.id~=id) then
        local entries=cannon and slots(a,n,id or -1) or {}
        mount(a,s.dial,entries)
        a.n=n
    end
    -- A pending selection is not a round in the breech. A loading or
    -- unloading weapon can still report the previous clip for one tick.
    local ready=id~=nil and clip~=nil and clip>0 and flags~=nil and (flags & 3)==0
    local active=ready and id or nil
    local now=try(clock,b)
    local continuous=now and a.time and now>=a.time and now-a.time<.75
    a.time=now
    local dirty=changed or a.id~=id or a.active~=active or a.flags~=flags or a.mgFlags~=mgFlags
    for _,row in ipairs(a.rows) do
        local stock
        if row.id<n then stock=try(reserve,counts,row.id) end
        local loaded=0
        if id==nil then loaded=nil
        elseif row.id==id and (flags==nil or (flags & 3)==0) then loaded=clip end
        dirty=setRow(row,row.id==active,loaded,stock) or dirty
        reload(row.meter,cannon,row.id,row.id==id and flags or nil,clip,now,continuous)
    end
    reload(a.mgMeter,mg,0,mgFlags,belt,now,continuous)
    if show(belt)~=a.last.belt then a.beltPending=true end
    write(a,"belt",show(belt))
    if dirty or (a.beltPending and now and now>=(a.logAt or 0)) then
        local rows={}
        for _,row in ipairs(a.rows) do
            rows[#rows+1]=("%d:%s=%s"):format(row.id+1,row.label,row.value)
        end
        note(("id=%s chamber=%s clip=%s flags=%s belt=%s mgFlags=%s highlight=%s %s"):format(
            show(id),show(active),show(clip),show(flags),show(belt),show(mgFlags),
            active and tostring(active+1) or "--",table.concat(rows," ")))
        a.beltPending=false;a.logAt=(now or 0)+1
    end
    a.id,a.active,a.flags,a.mgFlags=id,active,flags,mgFlags
end
return function(s,enabled,b)
    if not enabled then
        if s.ammo then
            try(function() s.ammo.panel:RemoveFromParent() end)
            s.ammo=nil
        end
        return
    end
    if not s.ammo then s.ammo={wait=0,last={},model=try(function() return s.vehicle:GetFName():ToString() end) or "?"} end
    local a=s.ammo
    local ok,err=pcall(update,s,a,b)
    if not ok then
        try(function() a.panel:RemoveFromParent() end)
        a.panel=nil;a.last={};a.wait=90
        if a.error~=err then a.error=err;note("panel error: "..tostring(err)) end
    end
end
end)()

local function step(x)
    local b=x and x.units
    local mode=b and b.opt and b.opt.SoloTankMode
    if (mode~=1 and mode~=2) or b.opt.SoloHullCompass==0 or x.client or x.leaving
        or x.unitError or x.explorer or not x.active or x.active~=x.expected or not x.round
        or b.locked or b.foreign or not valid(b.pc) then clear();return end
    local pc=b.pc
    if not panel and skip>0 then skip=skip-1;return end
    local v=vehicle(b)
    if not valid(v) or not valid(v.GunnerSeat) or not pc:IsLocalController() then
        clear();skip=5;return
    end
    local hud=pc:GetHUD()
    local hw=valid(hud) and hud.m_hudWidget
    if not hw or not valid(hw) then clear();skip=8;return end
    if panel and (not same(panel.vehicle,v) or not same(panel.hw,hw)
        or not valid(panel.dial) or not valid(panel.dial:GetParent())) then clear() end
    if pc.bShowMouseCursor or pc:IsDeploymentScreenVisible() or hud:IsDeploymentMapOpen()
        or b.game:IsGamePaused(pc) or try(field,hud,"bShowHUD")==false or not hw:IsVisible() then
        if panel and not panel.hidden then panel.dial:SetVisibility(1);panel.hidden=true end
        return
    end
    local view=pc.PlayerCameraManager:GetCameraRotation().Yaw
    local body=v:K2_GetActorRotation().Yaw
    if not angle(view) or not angle(body) then clear();return end
    if not panel then
        local canvas=canvasOf(hw)
        assert(valid(canvas),"HUD canvas unavailable")
        panel={vehicle=v,hw=hw}
        draw(panel,canvas)
        log(("attached v1.0.5 mode=%d vehicle=%s"):format(mode,v:GetFName():ToString()))
    end
    local s=panel
    if s.hidden then s.dial:SetVisibility(3);s.hidden=false end
    updateAmmo(s,b.opt.SoloTankAmmoHUD~=0,b)
    local rel=wrap(body-view)
    local yaw=gunYaw(s,v)
    if rel~=s.body then s.hull:SetRenderTransformAngle(rel);s.body=rel end
    if s.shown~=(yaw~=nil) then
        s.shown=yaw~=nil
        s.gun:SetVisibility(s.shown and 3 or 1)
        if s.shown then log(("live view=%.1f hull=%.1f gunLocal=%.1f"):format(view,body,yaw)) end
    end
    if yaw then
        local gun=wrap(rel+yaw)
        if gun~=s.barrel then s.gun:SetRenderTransformAngle(gun);s.barrel=gun end
    end
end

local lastError
return function(x,travelling)
    if not x then clear(travelling);skip=0;return end
    local ok,err=pcall(step,x)
    if not ok then
        clear();skip=150
        if lastError~=err then lastError=err;log("paused: "..tostring(err)) end
    end
end
end)()

local LocalUnits=(function()
-- Local infantry: session-owned actors only. Never call a player controller to drive an NPC.
local BUILD="Solo-2.0"
local function battleMap(name,sess)
    if type(name)~="string" or #name==0 then return false end
    local lo=name:lower()
    if lo=="mainmenu" or lo:find("frontend",1,true) or lo:find("transition",1,true) or lo:find("practice",1,true) then
        return false
    end
    if lo:find("_warfare",1,true) or lo:find("_offensive",1,true)
        or lo:find("_off_",1,true) or lo:find("_skirmish",1,true) or lo:find("_skm",1,true)
        or lo:find("_conquest",1,true) or lo:find("_control",1,true) or lo:find("_objective",1,true) then
        return true
    end
    -- Support modern unified persistent-level Scenario maps (Mortain, Elsenborn, Tobruk, Smolensk, Balaton, Juno, Seelow, Brecourt)!
    if sess and (sess.isScenarioUrl or sess.scenario or sess.quickLaunch) then
        return true
    end
    return false
end
-- Tunable single-player AI settings (centralized for future in-game difficulty/count panel)
local perSide=25 -- 50 AI bots total (25 Axis vs 25 Allies = 5 squads per side)
local cfg={allies=perSide,enemies=perSide,spawnGap=.25,respawn=5,range=28000,hold=1450,pace=.30,
    spreadScale=1.85,difficulty=1.4}
local DEBUG_STRIDE_PROBE=false
local MAX_AI_POOL_PER_TEAM=16
local function nativeFixActive()
    local ok,v=pcall(function() return os and os.getenv and os.getenv("HLL_BOTFIX_ACTIVE") end)
    return ok and v=="1"
end
local function note(s) log("NPC "..s) end
local function botFixLog(s)
    note(s)
    if not io or not io.open then return end
    local d=findBotFixDir()
    if not d then return end
    pcall(function()
        local f=io.open(d.."HLLBotFix.log","a")
        if f then
            local ts=(os and os.date) and os.date("%Y-%m-%d %H:%M:%S.000") or "0000-00-00 00:00:00.000"
            f:write("["..ts.."] [HLLBotFix] "..tostring(s).."\n")
            f:close()
        end
    end)
end
local function once(q,k,s)
    if q[k] then return end
    q[k]=true;note(s)
end
local function read(f,default)
    local ok,v=pcall(f)
    if ok and v~=nil then return v end
    return default
end
local function _isValid(o) return o:IsValid() end
local function _sysIsValid(sys,o) return sys:IsValid(o) end
local function obj(o)
    if o==nil then return false end
    local ok,v=pcall(_isValid,o)
    return ok and v==true
end
local function liveObj(b,o)
    if not obj(o) then return false end
    if b and obj(b.sys) then
        local ok,v=pcall(_sysIsValid,b.sys,o)
        return ok and v==true
    end
    return true
end
local classCache={}
local function findClass(clsPath)
    if type(clsPath)~="string" then return nil end
    local cached=classCache[clsPath]
    if cached==false then return nil end
    if cached~=nil and obj(cached) then return cached end
    local ok,found=pcall(StaticFindObject,clsPath)
    if ok and obj(found) then
        classCache[clsPath]=found
        return found
    end
    classCache[clsPath]=false
    return nil
end
local function kind(o,cls)
    if not obj(o) then return false end
    if type(cls)=="string" then
        local c=findClass(cls)
        if not c then return false end
        return o:IsA(c)
    end
    return obj(cls) and o:IsA(cls)
end
local function isDynamicSpawn(a)
    return (kind(a,"/Script/HLL.DynamicSpawn")
        or kind(a,"/Script/HLL.ForwardPosition")
        or kind(a,"/Script/HLL.MobileSpawn"))
        and not kind(a,"/Script/HLL.BaseLineSectorSpawn")
end
local function destroyAIController(ai)
    if not obj(ai) then return false end
    if not kind(ai,"/Script/HLL.ShooterAIController") or kind(ai,"/Script/Engine.PlayerController") then return false end
    pcall(function() if obj(ai:K2_GetPawn()) then ai:UnPossess() end end)
    return pcall(function() ai:SetLifeSpan(0.01) end)
end
local function id(o)
    if obj(o) then return o:GetFullName() end
    return nil
end
local function same(a,b)
    local k=id(a)
    return k~=nil and k==id(b)
end
local function short(o)
    return obj(o) and o:GetFName():ToString() or "-"
end
local function enum(name,key,default)
    local e=StaticFindObject("/Script/HLL."..name)
    if not obj(e) then return default end
    local out
    e:ForEachName(function(n,v)
        if str(n):match("([^:]+)$")==key then out=v;return true end
    end)
    if out~=nil then return out end
    return default
end
local function nitems(arr,limit)
    local n=arr:GetArrayNum()
    assert(n and n>=0 and n<=(limit or 16384),"unexpected array length "..tostring(n))
    return n
end
local function index(arr,o)
    local key=id(o)
    if not key then return end
    for i=1,nitems(arr) do if id(arr[i])==key then return i end end
end
local function register(arr,o)
    local i=index(arr,o)
    if i then return i end
    i=nitems(arr)+1
    arr[i]=o
    assert(index(arr,o)==i,"roster insertion was not retained")
    return i
end
local function deployedCount(gm) return #gm.m_deployedPlayerControllers end
local function markDeployed(gm,bot,active)
    assert(kind(bot.ai,"/Script/HLL.ShooterAIController") and id(bot.ai)==bot.owner,"non-NPC set entry")
    local listed=gm.m_deployedPlayerControllers
    if active then
        if not listed:Contains(bot.ai) then listed:Add(bot.ai) end
        assert(listed:Contains(bot.ai),"controller not present in deployment set")
    elseif listed:Contains(bot.ai) then listed:Remove(bot.ai) end
    return #listed
end
local function alone(x,st)
    local b=x.units
    local lf=readLanIniFlags()
    local isLanMulti=(b and b.opt and (b.opt.LanEnabled==1 or b.opt.PvEServerMode==1))
        or (x and (x.lanHost or x.pveServer)) or lf.multi
    local maxHumans=isLanMulti and ((b and b.opt and b.opt.LanMaxPlayers) or lf.maxPlayers or 16) or 1
    if not b then
        local n=st.PlayerArray:GetArrayNum()
        if n==1 then return true end
        if isLanMulti and n>=1 and n<=16384 then
            local humans=0
            for i=1,n do
                local q=st.PlayerArray[i]
                if obj(q) and not q.bIsABot then humans=humans+1 end
            end
            if humans>=1 and humans<=maxHumans then return true end
        end
        if x and x.autoTest and n>1 and n<=16384 then
            local humans,bots=0,{}
            for i=1,n do
                local q=st.PlayerArray[i]
                if obj(q) then
                    if q.bIsABot then bots[#bots+1]=q else humans=humans+1 end
                end
            end
            if humans==1 and #bots>0 then
                for _,q in ipairs(bots) do
                    local own=read(function() return q:GetOwner() end)
                    if obj(own) and kind(own,"/Script/HLL.ShooterAIController") then
                        destroyAIController(own)
                    end
                    pcall(function() q:K2_DestroyActor() end)
                end
                if not x.orphanBotsCleaned then
                    x.orphanBotsCleaned=true
                    botFixLog(("AutoTest cleaned %d carried-over bot PlayerStates on %s (remaining=%d)"):format(
                        #bots,tostring(x.active),st.PlayerArray:GetArrayNum()))
                end
                return st.PlayerArray:GetArrayNum()==1
            end
        end
        return false
    end
    if b.foreign or id(st)~=b.world then return false end
    local n=st.PlayerArray:GetArrayNum()
    local function deny(reason,detail)
        if not b.aloneFailLogged then
            b.aloneFailLogged=true
            botFixLog(("alone() failed: reason=%s n=%s slots=%d %s"):format(
                reason,tostring(n),#(b.slots or {}),detail or ""))
        end
        return false
    end
    if not n or n<1 or n>16384 then return deny("count","limit=16384") end
    local clk=(os and os.clock) and os.clock() or nil
    if n==1 then
        local q=st.PlayerArray[1]
        local key=id(q)
        if key==b.human and not q.bIsABot then
            if clk then b.aloneOkAt=clk end
            return true
        end
    elseif clk and b.aloneOkAt and clk<b.aloneOkAt+1.0 then
        return true
    end
    local seen={}
    local humans=0
    for i=1,n do
        local q=st.PlayerArray[i]
        local key=id(q)
        if not key or seen[key] then
            return deny("dup",("idx=%d key=%s"):format(i,tostring(key)))
        end
        seen[key]=true
        if key==b.human then
            if q.bIsABot then
                return deny("foreign",("idx=%d key=%s humanIsBot=true"):format(i,tostring(key)))
            end
            humans=humans+1
        elseif isLanMulti and not q.bIsABot then
            humans=humans+1
            if humans>maxHumans then
                return deny("lan_cap",("humans=%d max=%d"):format(humans,maxHumans))
            end
        elseif not b.roster[key] or not q.bIsABot then
            return deny("foreign",("idx=%d key=%s inRoster=%s isBot=%s"):format(
                i,tostring(key),tostring(b.roster[key]~=nil),tostring(q.bIsABot)))
        end
    end
    if seen[b.human]~=true then
        return deny("missing_human","human="..tostring(b.human))
    end
    if clk then b.aloneOkAt=clk end
    return true
end
-- Shuffle a private deck per faction. A pair of squads uses the complete
-- infantry pool once; the slots, not their disposable pawns, own the choices.
local function shuffled(src)
    local out={}
    for i,v in ipairs(src) do
        local j=math.random(i)
        out[i]=out[j];out[j]=v
    end
    return out
end
-- Cap HeavyMachineGunner to 2 per team when target<=30 (units 1 & 2 -> ord 2 & 8)
-- and hard cap 3 per team when target>30 (adds unit 6 -> ord 32; <=1 MG/squad),
-- equipping 100% of Axis HeavyMachineGunner bots with MG42 (LoadoutID=1, never MG34),
-- and true non-discarding bag-shuffle across the remaining 7 infantry roles.
local function mgCapForTeam(b,team)
    local target
    if b and b.opt then
        target=(team==b.side) and b.opt.Friendly or b.opt.Enemy
    else
        target=(team==(b and b.side or 1)) and cfg.allies or cfg.enemies
    end
    target=tonumber(target) or perSide
    if target<=0 then return 0 end
    return (target>30) and 3 or 2
end
-- Unified effective faction resolver (Req 4c: Custom Faction vs Faction, Cross-Theater & Civil War)
-- solo.ini FactionTeam1 (Team 1 = Axis slot) / FactionTeam2 (Team 2 = Allies slot):
--   0=Map Default, 1=GER (EFaction 0), 2=US (1), 3=RUS (2), 4=GB (3), 5=DAK (4), 6=B8A (5)
local FACTION_OPT_INFO={
    [1]={efac=0, code="GER", name="Germany",         mask=1,  prefix="GER", weapon="Weap_Kar98_V2",           desert=false, mg42=true},
    [2]={efac=1, code="US",  name="UnitedStates",    mask=2,  prefix="US",  weapon="Weap_Garand_V2",          desert=false, mg42=false},
    [3]={efac=2, code="RU",  name="Russia",          mask=4,  prefix="RU",  weapon="Weap_MosinNagant_9130_V2", desert=false, mg42=false},
    [4]={efac=3, code="COM", name="Commonwealth",    mask=8,  prefix="COM", weapon="Weap_LeeEnfieldNo4Mk1",   desert=false, mg42=false},
    [5]={efac=4, code="GER", name="Ger_DAK",         mask=16, prefix="GER", weapon="Weap_Kar98_V2",           desert=true,  mg42=true},
    [6]={efac=5, code="COM", name="Brit_EighthArmy", mask=32, prefix="COM", weapon="Weap_SMLE_No1mk3",        desert=true,  mg42=false},
}
local function nativeFactionOptForMap(team,mapName)
    local m=tostring(mapName or ""):lower()
    if m:match("^elalamein") or m:match("^ela_") or m:find("tobruk",1,true) or m:match("^tob_") or m:find("tob_",1,true) then
        return (team==1) and 5 or 6
    end
    if team==1 then return 1 end
    if m:match("^driel") or m:match("^drl_") or m:find("juno",1,true) or m:match("^jun_") or m:find("jun_",1,true) then return 4 end
    if m:match("^kharkov") or m:match("^kursk") or m:match("^sta_") or m:match("^kha_") or m:match("^stalingrad")
        or m:find("smolensk",1,true) or m:match("^smol") or m:match("^smo_") or m:find("smo_",1,true)
        or m:find("seelow",1,true) or m:match("^see_") or m:find("see_",1,true)
        or m:find("balaton",1,true) or m:match("^bal_") or m:match("^blt_") or m:find("blt_",1,true) then
        return 3
    end
    return 2
end
local soloFacCache={t=-99,f1=0,f2=0}
local function readSoloCustomFactions()
    local tnow=(os and os.clock) and os.clock() or 0
    if soloFacCache.t>=0 and (tnow-soloFacCache.t)<2.0 then
        return soloFacCache.f1,soloFacCache.f2
    end
    soloFacCache.t=tnow
    local f1,f2=0,0
    if io and io.open then
        local d=findBotFixDir()
        local f=d and io.open(d.."solo.ini","r") or nil
        if f then
            for line in f:lines() do
                local v1=line:match("^%s*FactionTeam1%s*=%s*(%d+)")
                if v1 then f1=math.max(0,math.min(6,math.floor(tonumber(v1) or 0))) end
                local v2=line:match("^%s*FactionTeam2%s*=%s*(%d+)")
                if v2 then f2=math.max(0,math.min(6,math.floor(tonumber(v2) or 0))) end
            end
            f:close()
        end
    end
    soloFacCache.f1=f1;soloFacCache.f2=f2
    return f1,f2
end
local function effectiveFactionOpt(b,team,mapName)
    local optVal=0
    local opt=(b and b.opt) or (session and session.units and session.units.opt)
    if opt then
        optVal=(team==1) and (opt.FactionTeam1 or 0) or (opt.FactionTeam2 or 0)
    else
        local f1,f2=readSoloCustomFactions()
        optVal=(team==1) and f1 or f2
    end
    optVal=math.floor(tonumber(optVal) or 0)
    if optVal>=1 and optVal<=6 then return optVal,true end
    if ModHost and ModHost.active and ModHost.manifest then
        local mFac=(team==1) and (ModHost.manifest.baseFacOpt1 or 0) or (ModHost.manifest.baseFacOpt2 or 0)
        if mFac>=1 and mFac<=6 then return mFac,true end
    end
    return nativeFactionOptForMap(team,mapName or (b and b.map) or ""),false
end
local function effectiveFactionInfo(b,team,mapName)
    local optVal,overridden=effectiveFactionOpt(b,team,mapName)
    return FACTION_OPT_INFO[optVal] or FACTION_OPT_INFO[1],overridden,optVal
end
local function isCivilWarMatch(b,mapName)
    local o1=effectiveFactionOpt(b,1,mapName)
    local o2=effectiveFactionOpt(b,2,mapName)
    local i1,i2=FACTION_OPT_INFO[o1],FACTION_OPT_INFO[o2]
    return (o1==o2) or (i1 and i2 and i1.code==i2.code)
end
local function enforceMgCap(b,bot)
    if not b or not bot or bot.roleName~="HeavyMachineGunner" then return end
    local cap=math.min(3,mgCapForTeam(b,bot.team))
    local activeMgs=0
    for _,u in ipairs(b.slots or {}) do
        if u~=bot and u.team==bot.team and u.roleName=="HeavyMachineGunner" and (u.alive or u.enabled) then
            if u.alive or (u.ord or 999)<(bot.ord or 999) then
                activeMgs=activeMgs+1
            end
        end
    end
    if activeMgs>=cap then
        local fallbackRole=enum("EPlayerRole","Rifleman",0) or b.role or 0
        bot.roleId=fallbackRole
        bot.roleName="Rifleman"
        bot.loadoutId=0
        bot.outfit=nil
        botFixLog(("MG cap enforced team=%d cap=%d (active=%d) -> demoted %s to Rifleman"):format(
            bot.team,cap,activeMgs,tostring(bot.tag)))
    else
        local fi=effectiveFactionInfo(b,bot.team)
        bot.loadoutId=fi.mg42 and 1 or 0
    end
end
local ROCKET_LAUNCHER_TOKENS={"bazooka","panzerschreck","panzershreck","piat","m1a1rocket","panzerfaust"}
local AT_RIFLE_TOKENS={"ptrs","boys"}
local function isRocketLauncherName(s)
    if type(s)~="string" or s=="" then return false end
    local low=s:lower()
    if low:find("ptrs",1,true) or low:find("boys",1,true) then return false end
    for _,tok in ipairs(ROCKET_LAUNCHER_TOKENS) do
        if low:find(tok,1,true) then return true end
    end
    return false
end
local function isAtRifleName(s)
    if type(s)~="string" or s=="" then return false end
    local low=s:lower()
    for _,tok in ipairs(AT_RIFLE_TOKENS) do
        if low:find(tok,1,true) then return true end
    end
    return false
end
local function resolveAntiTankLoadoutId(b,team,forbidAt)
    if not b or (team~=1 and team~=2) then return 0 end
    local forbid=(forbidAt==true)
    local fi,overridden,fOpt=effectiveFactionInfo(b,team,b.map)
    b.atLoadoutRes=b.atLoadoutRes or {}
    local cacheKey=tostring(team)..":"..tostring(fOpt)..(forbid and ":noat" or ":at")
    local cached=b.atLoadoutRes[cacheKey]
    if cached then return cached.id end
    local facName=fi.name
    local wantFac
    if overridden then
        wantFac=fi.efac
    else
        if obj(b.state) then
            wantFac=read(function() return team==1 and b.state.AxisFaction or b.state.AlliedFaction end)
        end
        if type(wantFac)~="number" and team==b.side and obj(b.pc) and obj(b.pc.PlayerState) then
            wantFac=read(function() return b.pc.PlayerState:GetPlayerFaction() end)
        end
        if type(wantFac)~="number" then
            for _,u in ipairs(b.slots or {}) do
                if u.team==team and obj(u.ps) then
                    local pf=read(function() return u.ps:GetPlayerFaction() end)
                    if type(pf)=="number" then wantFac=pf;break end
                end
            end
        end
        if type(wantFac)~="number" then
            wantFac=enum("EFaction",facName) or fi.efac
        end
    end
    local tl
    -- 1. Prefer map-level loadout override ONLY when faction is NOT overridden
    if not overridden then
        for _,src in ipairs({b.state,b.gm}) do
            if not obj(tl) and obj(src) then
                local ovr=read(function()
                    return team==1 and src.AxisLoadoutOverrideData or src.AlliesLoadoutOverrideData
                end)
                if obj(ovr) and kind(ovr,"/Script/HLL.HLLTeamLoadouts") then tl=ovr end
            end
        end
    end
    -- 2. Primary lookup via UShooterGameInstance.Loadouts TMap<EFaction, UHLLTeamLoadouts*>
    local gi=session and session.gi
    if not obj(tl) and obj(gi) and type(wantFac)=="number" then
        pcall(function()
            local lmap=gi.Loadouts
            if lmap and lmap.ForEach then
                lmap:ForEach(function(k,v)
                    if obj(tl) then return end
                    local kv=read(function() return k:get() end)
                    local vv=read(function() return v:get() end)
                    if kv==wantFac and obj(vv) then tl=vv end
                end)
            end
        end)
    end
    -- 3. Fallback scan of live UHLLTeamLoadouts DataAssets matched by faction token
    if not obj(tl) then
        local allTl=read(function() return FindAllOf("HLLTeamLoadouts") end) or {}
        local bestScore=0
        for _,cand in ipairs(allTl) do
            if obj(cand) then
                local nm=(short(cand).." "..(id(cand) or "")):lower()
                if not nm:find("default__",1,true) then
                    local sc=0
                    if facName=="Ger_DAK" then
                        if nm:find("dak",1,true) or nm:find("afrika",1,true) then sc=3
                        elseif nm:find("ger",1,true) then sc=1 end
                    elseif facName=="Germany" then
                        if nm:find("ger",1,true) and not nm:find("dak",1,true) and not nm:find("afrika",1,true) then sc=3 end
                    elseif facName=="Brit_EighthArmy" then
                        if nm:find("8th",1,true) or nm:find("eighth",1,true) or nm:find("desert",1,true) then sc=3
                        elseif nm:find("brit",1,true) or nm:find("gb",1,true) or nm:find("com",1,true) or nm:find("uk",1,true) then sc=1 end
                    elseif facName=="Commonwealth" then
                        if (nm:find("brit",1,true) or nm:find("gb",1,true) or nm:find("com",1,true) or nm:find("uk",1,true))
                            and not nm:find("8th",1,true) and not nm:find("eighth",1,true) and not nm:find("desert",1,true) then sc=3 end
                    elseif facName=="Russia" then
                        if nm:find("rus",1,true) or nm:find("sov",1,true) then sc=3 end
                    elseif facName=="Canadian" then
                        if nm:find("can",1,true) then sc=3 end
                    else
                        if not nm:find("rus",1,true) and (nm:find("usa",1,true) or nm:find("unitedstates",1,true) or nm:find("american",1,true)
                            or nm:match("[^%a]us[^%a]") or nm:match("^us[^%a]") or nm:match("[^%a]us$")) then sc=3 end
                    end
                    if sc>bestScore then bestScore=sc;tl=cand end
                end
            end
        end
    end
    if obj(tl) then
        local arr=read(function() return tl.AntiTank end)
        local n=arr and (read(function() return nitems(arr,16) end,0) or 0) or 0
        if n>0 then
            if forbid then
                local bestClean,bestNoRifle
                for i=1,n do
                    local lo=read(function() return arr[i] end)
                    if lo and read(function() return lo.Availability end,0)~=2 then
                        local items=read(function() return lo.LoadoutItems end)
                        local cnt=items and (read(function() return nitems(items,16) end,0) or 0) or 0
                        local hasRocket,hasAtRifle=false,false
                        for j=1,cnt do
                            local entry=read(function() return items[j] end)
                            local handle=entry and read(function() return entry.LoadoutItem end)
                            if handle then
                                local rname=str(read(function() return handle.RowName end,""))
                                if isRocketLauncherName(rname) then hasRocket=true end
                                if isAtRifleName(rname) then hasAtRifle=true end
                                local dt=read(function() return handle.DataTable end)
                                if obj(dt) and rname~="" and rname~="None" then
                                    local row=read(function() return dt:FindRow(rname) end)
                                    if row then
                                        local w=read(function() return row.Weapon end)
                                        local wShort=obj(w) and short(w) or ""
                                        local wFull=obj(w) and id(w) or tostring(w or "")
                                        local dname=str(read(function() return row.DisplayName end,""))
                                        if isRocketLauncherName(wShort) or isRocketLauncherName(wFull) or isRocketLauncherName(dname) then hasRocket=true end
                                        if isAtRifleName(wShort) or isAtRifleName(wFull) or isAtRifleName(dname) then hasAtRifle=true end
                                    end
                                end
                            end
                        end
                        if not hasRocket and not hasAtRifle and bestClean==nil then bestClean=i-1 end
                        if not hasAtRifle and bestNoRifle==nil then bestNoRifle=i-1 end
                    end
                end
                local chosen=(bestClean~=nil) and bestClean or ((bestNoRifle~=nil) and bestNoRifle or 0)
                b.atLoadoutRes[cacheKey]={id=chosen,nativeRocket=false,forbidAt=true,asset=short(tl)}
                botFixLog(("AntiTank loadout (ForbidAiAtWeapons=1) team=%d faction=%s asset=%s -> LoadoutID=%d [of %d kits]"):format(
                    team,facName,short(tl),chosen,n))
                return chosen
            end
            for i=1,n do
                local lo=read(function() return arr[i] end)
                if lo and read(function() return lo.Availability end,0)~=2 then
                    local items=read(function() return lo.LoadoutItems end)
                    local cnt=items and (read(function() return nitems(items,16) end,0) or 0) or 0
                    for j=1,cnt do
                        local entry=read(function() return items[j] end)
                        local handle=entry and read(function() return entry.LoadoutItem end)
                        if handle then
                            local rname=str(read(function() return handle.RowName end,""))
                            if isRocketLauncherName(rname) then
                                b.atLoadoutRes[cacheKey]={id=i-1,nativeRocket=true,weapon=rname,asset=short(tl)}
                                botFixLog(("AntiTank loadout resolved team=%d faction=%s asset=%s -> LoadoutID=%d (%s) [of %d kits]"):format(
                                    team,facName,short(tl),i-1,rname,n))
                                return i-1
                            end
                            local dt=read(function() return handle.DataTable end)
                            if obj(dt) and rname~="" and rname~="None" then
                                local row=read(function() return dt:FindRow(rname) end)
                                if row then
                                    local w=read(function() return row.Weapon end)
                                    local wShort=obj(w) and short(w) or ""
                                    local wFull=obj(w) and id(w) or tostring(w or "")
                                    local dname=str(read(function() return row.DisplayName end,""))
                                    if isRocketLauncherName(wShort) or isRocketLauncherName(wFull) or isRocketLauncherName(dname) then
                                        local matched=(wShort~="" and wShort or rname)
                                        b.atLoadoutRes[cacheKey]={id=i-1,nativeRocket=true,weapon=matched,asset=short(tl)}
                                        botFixLog(("AntiTank loadout resolved team=%d faction=%s asset=%s -> LoadoutID=%d (%s) [of %d kits]"):format(
                                            team,facName,short(tl),i-1,matched,n))
                                        return i-1
                                    end
                                end
                            end
                        end
                    end
                end
            end
            b.atLoadoutRes[cacheKey]={id=0,nativeRocket=false,asset=short(tl)}
            botFixLog(("AntiTank loadout team=%d faction=%s asset=%s has no native rocket kit (%d kits) -> LoadoutID=0 + rocket fallback"):format(
                team,facName,short(tl),n))
            return 0
        end
    end
    return 0
end
local function preloadTargetFactionLoadouts(b,mapName)
    local gi=session and session.gi
    local wantSet={}
    local anyOverridden=false
    for team=1,2 do
        local fi,overridden,fOpt=effectiveFactionInfo(b,team,mapName)
        if overridden then
            anyOverridden=true
            wantSet[fi.efac]={team=team,fi=fi,opt=fOpt}
        end
    end
    if not anyOverridden then return end
    local sig=tostring(wantSet[0] and 1 or 0)
    do
        local parts={}
        for team=1,2 do
            local fi,ov,fOpt=effectiveFactionInfo(b,team,mapName)
            parts[#parts+1]=tostring(team).."="..tostring(ov and fOpt or 0)
        end
        sig=table.concat(parts,",")
    end
    if b and b.preloadedLoadoutSig==sig then return end
    local loaded={}
    if obj(gi) then
        pcall(function()
            local lmap=gi.Loadouts
            if lmap and lmap.ForEach then
                lmap:ForEach(function(k,v)
                    local kv=read(function() return k:get() end)
                    local vv=read(function() return v:get() end)
                    if type(kv)=="number" and wantSet[kv] and obj(vv) then
                        loaded[kv]=short(vv)
                    end
                end)
            end
        end)
    end
    -- Also inspect UHLLSettings CDO if any target EFaction's UHLLTeamLoadouts isn't materialized in gi.Loadouts yet
    local missing=false
    for efac in pairs(wantSet) do
        if not loaded[efac] then missing=true; break end
    end
    if missing then
        pcall(function()
            local settings=StaticFindObject("/Script/HLL.Default__HLLSettings")
            if obj(settings) then
                for _,prop in ipairs({"Loadouts","TeamLoadouts","FactionLoadouts"}) do
                    local smap=read(function() return settings[prop] end)
                    if smap and smap.ForEach then
                        smap:ForEach(function(k,v)
                            local kv=read(function() return k:get() end)
                            if type(kv)=="number" and wantSet[kv] and not loaded[kv] then
                                local vv=read(function() return v:get() end)
                                if obj(vv) then
                                    loaded[kv]=short(vv)
                                elseif type(vv)=="string" and vv~="" then
                                    local a=read(function() return LoadAsset(vv) end)
                                    if obj(a) then loaded[kv]=short(a) end
                                end
                            end
                        end)
                    end
                end
            end
        end)
    end
    if b then b.preloadedLoadoutSig=sig end
    local summary={}
    for efac,info in pairs(wantSet) do
        summary[#summary+1]=("%s=%s"):format(info.fi.name,tostring(loaded[efac] or "pending"))
    end
    botFixLog(("CustomFaction loadouts check [%s] -> %s"):format(sig,table.concat(summary,", ")))
end
local function squadPlan(map)
    local roles,seen={},{}
    for _,key in ipairs({"Rifleman","Assault","AutomaticRifleman","Medic","Support","AntiTank","Engineer"}) do
        local v=enum("EPlayerRole",key)
        if v~=nil and not seen[v] then
            roles[#roles+1]={key=key,value=v};seen[v]=true
        else note("unavailable infantry role: "..key) end
    end
    local mgVal=enum("EPlayerRole","HeavyMachineGunner")
    local mgRole=mgVal~=nil and {key="HeavyMachineGunner",value=mgVal} or nil
    if not mgRole then note("unavailable infantry role: HeavyMachineGunner") end
    local officer={key="Officer",value=enum("EPlayerRole","Officer",9)}
    local sides={{pool={},squadUsed={},mgCount=0},{pool={},squadUsed={},mgCount=0}}
    local function drawNonMg(s)
        if #roles==0 then return officer end
        if #s.pool==0 then s.pool=shuffled(roles) end
        for i=#s.pool,1,-1 do
            local r=s.pool[i]
            if not s.squadUsed[r.value] then
                table.remove(s.pool,i)
                s.squadUsed[r.value]=true
                return r
            end
        end
        local fresh=shuffled(roles)
        local picked
        for i=#fresh,1,-1 do
            if not s.squadUsed[fresh[i].value] then
                picked=table.remove(fresh,i)
                break
            end
        end
        for _,r in ipairs(fresh) do s.pool[#s.pool+1]=r end
        picked=picked or table.remove(s.pool) or roles[1]
        s.squadUsed[picked.value]=true
        return picked
    end
    return function(t,ordinal)
        local s=sides[t]
        local unit=math.ceil(ordinal/6)
        local pos=(ordinal-1)%6+1
        if pos==1 then
            s.squadUsed={}
            return officer.value,officer.key,0
        end
        if pos==2 and mgRole and s.mgCount<3 and (unit==1 or unit==2 or unit==6) then
            s.mgCount=s.mgCount+1
            local loadoutId=(t==1) and 1 or 0
            return mgRole.value,mgRole.key,loadoutId
        end
        local role=drawNonMg(s)
        return role.value,role.key,0
    end
end
local function addSlot(b,t,now)
    local i=#b.slots+1
    local ord=(b.teamSlots[t] or 0)+1
    b.teamSlots[t]=ord
    local roleId,roleName,loadoutId=b.pick(t,ord)
    local unit=math.ceil(ord/6)
    local s={roleId=roleId,roleName=roleName,loadoutId=loadoutId or 0,
        num=i,ord=ord,team=t,unit=unit,leader=(ord-1)%6==0,
        tag=("[BOT] %s-%02d"):format(t==1 and "Axis" or "Allies",ord),
        nextLife=now,life=0,faults=0,due=now,phase="wait"}
    b.slots[i]=s
    local sideUnits=b.sections[t]
    local q=sideUnits[unit] or {members={}}
    sideUnits[unit]=q
    q.members[#q.members+1]=s
    return s
end
local function ensureSlots(b,wantFriendly,wantEnemy,now)
    local fTeam,eTeam=b.side,3-b.side
    local want={[fTeam]=wantFriendly,[eTeam]=wantEnemy}
    local added=0
    while (b.teamSlots[fTeam] or 0)<want[fTeam] or (b.teamSlots[eTeam] or 0)<want[eTeam] do
        if (b.teamSlots[fTeam] or 0)<want[fTeam] then addSlot(b,fTeam,now);added=added+1 end
        if (b.teamSlots[eTeam] or 0)<want[eTeam] then addSlot(b,eTeam,now);added=added+1 end
    end
    if added>0 then
        b.cpu=math.max(3,math.ceil(#b.slots/12))
    end
end
local function newSet(x,st,pc,now)
    local human=pc.PlayerState
    local side=human.RepPlayerInfo.PlayerTeam
    if side~=1 and side~=2 then return end
    local role=enum("EPlayerRole","Rifleman")
    if not role then return end
    classCache={}
    local b={world=id(st),map=x.active,human=id(human),side=side,role=role,unitsByTeam={{},{}},
        primary=enum("EHLLInventorySlot","WS_Primary",0),
        clsBot=findClass("/Script/HLL.ShooterBot"),
        clsAI=findClass("/Script/HLL.ShooterAIController"),
        clsPlatoon=findClass("/Script/HLL.HLLPlatoon"),
        queries=0,nextBirth=now,nextBirthWall=0,nextWaveAt=0,waveActive=false,spawnedSinceQuiet=false,
        lastSpawnTickNow=-1,avgBirthMs=6.0,roster={},slots={},sections={{},{}},teamSlots={0,0},
        aiPool={{},{}},spawnCache={},
        turn=1,deathBatch=0,objectives={},recent={},births=0,friendlyBirths=0,wornLifeLogCount=0,retiringPS={}}
    shotAudioLog.n=0;shotAudioLog.mg=0
    b.pick=squadPlan(b.map)
    ensureSlots(b,cfg.allies,cfg.enemies,now)
    b.stride=0;b.cpu=math.max(3,math.ceil(#b.slots/12))
    x.units=b
    note(("ready %s humanSide=%d allies=%d enemies=%d role=%d slot=%d"):format(
        x.active,side,cfg.allies,cfg.enemies,role,b.primary))
    return b
end
local function who(p)
    return kind(p,"/Script/HLL.ShooterPlayerState") and p.RepPlayerInfo.PlayerTeam or 0
end
local function controlled(bot)
    local ai=bot.ai
    return kind(ai,"/Script/HLL.ShooterAIController") and ai:GetFullName()==bot.owner
        and not kind(ai,"/Script/Engine.PlayerController")
end
local function myBody(bot)
    return controlled(bot) and kind(bot.pawn,"/Script/HLL.ShooterBot")
        and bot.body~=nil and bot.pawn:GetFullName()==bot.body and id(bot.ai:K2_GetPawn())==bot.body
end
local function healthy(p)
    return kind(p,"/Script/HLL.ShooterCharacter") and p:GetCurrentHealth()>0
end
local function v3(x,y,z) return {X=x,Y=y,Z=z} end
local function vec(v)
    if not v then return end
    local x,y,z=v.X,v.Y,v.Z
    if type(x)~="number" or type(y)~="number" or type(z)~="number" then return end
    if math.abs(x)<5e6 and math.abs(y)<5e6 and math.abs(z)<5e6 then return v3(x,y,z) end
end
local function loc(o) return obj(o) and vec(o:K2_GetActorLocation()) or nil end
local function dist(a,b)
    return math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2)
end
local function step(a,x,y,h) return v3(a.X+x,a.Y+y,a.Z+(h or 0)) end
local function bearing(p,q) return math.atan(q.Y-p.Y,q.X-p.X) end
local function trans(pos,yaw)
    return {Translation=pos,Rotation={X=0,Y=0,Z=math.sin(yaw*.5),W=math.cos(yaw*.5)},Scale3D=v3(1,1,1)}
end
local function shapeAsset(path,class)
    local name=path:match("[^/]+$")
    local address=path.."."..name..(class and "_C" or "")
    local found=StaticFindObject(address)
    if obj(found) then return found end
    if class then
        pcall(LoadAsset,path.."."..name)
        found=StaticFindObject(address)
        if obj(found) then return found end
        pcall(LoadAsset,path)
        found=StaticFindObject(address)
        if obj(found) then return found end
    end
    return LoadAsset(address)
end

-- Minimal floor-probing helpers used ONLY for safe bot spawn & System GR placement.
-- ALL bot locomotion, pathfinding, vaulting, crouching/proning, aiming & combat run
-- natively in compiled C++ inside HLLBotFix (ai_engine.cpp).
local clearColor=rgba(0,0,0,0)
local function resolveHitRef(z)
    if not z then return end
    local value=read(function() return z:Get() end)
    if obj(value) then return value end
    if obj(z) then return z end
end
local function trace(b,source,a,d,width,channel)
    local sys=b.sys
    if not obj(sys) then return nil end
    local out={}
    b.queries=b.queries+1
    if width then
        return sys:CapsuleTraceSingle(source,a,d,30,53,0,false,{},0,out,true,clearColor,clearColor,0)
    end
    local hit=sys:LineTraceSingle(source,a,d,channel or b.traceChannel or 0,false,{},0,out,true,clearColor,clearColor,0)
    if not hit then return false end
    local pt=vec(out.ImpactPoint) or vec(out.Location)
    if pt then
        local norm=vec(out.ImpactNormal)
        return true,pt,norm and norm.Z,norm,out
    end
    return true,nil,nil,nil,out
end
-- Universal Water Volume & Roof/Elevated-Structure Guard (fixes Carentan/PHL underwater & rooftop GR/spawn bugs!)
local _badSurfaceTokens={
    "water","river","ocean","lake","canal","pond","swamp","flood","marsh","stream","creek","puddle","seabed",
    "roof","house","building","barn","shed","garage","warehouse","church","chapel","bunker","wall","ruin",
    "shop","store","hotel","factory","station","villa","farm","stable","mill","tower","ceiling","attic",
    "balcony","canopy","awning","tent","scaffold","train","wagon","crate","container","sandbag","hedge",
    "bush","foliage","branch","leaves","hay","wreck","road","bridge","vehicle","truck","tank","wire",
    "fence","spawn","bot","player","tree","debris","chimney","gable","shingle","tile","gutter","truss"
}
local _waterIncludeTokens={"water","river","canal","swamp","flood","marsh","drown","submerg","pond","lake","ocean","sea","stream"}
local _waterExcludeTokens={
    "defaultphysicsvolume","watertower","waterpump","waterwheel","watermill","watertrough","watertank",
    "waterpipe","watercan","waterfall","waterbottle","bridge","bank","dock","pier","boat","ship","barge",
    "wall","post","sign","crate","barrel","hydrant","well","fountain","puddle","bucket","hose","sprinkler",
    "navmesh","postprocess","lightmass","audio","cull","precomputed","blocking","foliage","grass","reed","bush","tree","rock",
    "landscape","streaming","terrain","ground","floor"
}
local function hasWaterKeyword(nm)
    if type(nm)~="string" or #nm==0 then return false end
    local low=nm:lower()
    for _,ex in ipairs(_waterExcludeTokens) do
        if low:find(ex,1,true) then return false end
    end
    for _,inc in ipairs(_waterIncludeTokens) do
        if low:find(inc,1,true) then return true end
    end
    return false
end
local function extractActorBounds(b,v)
    local ox,oy,oz,ex,ey,ez
    read(function()
        local o,e={X=0,Y=0,Z=0},{X=0,Y=0,Z=0}
        local r1,r2=v:GetActorBounds(false,o,e)
        local bo=(type(o.X)=="number" and o) or (type(r1)=="table" and type(r1.X)=="number" and r1) or nil
        local be=(type(e.X)=="number" and e) or (type(r2)=="table" and type(r2.X)=="number" and r2) or nil
        if bo and be and (be.X>10 or be.Y>10) then
            ox,oy,oz,ex,ey,ez=bo.X,bo.Y,bo.Z,be.X,be.Y,be.Z
        end
    end)
    if not ox and obj(b.sys) then
        read(function()
            local comp=v.BrushComponent or v.StaticMeshComponent or v.RootComponent
            if obj(comp) then
                local o,e={X=0,Y=0,Z=0},{X=0,Y=0,Z=0}
                local sr=0
                b.sys:GetComponentBounds(comp,o,e,sr)
                if type(o.X)=="number" and type(e.X)=="number" and (e.X>10 or e.Y>10) then
                    ox,oy,oz,ex,ey,ez=o.X,o.Y,o.Z,e.X,e.Y,e.Z
                end
            end
        end)
    end
    if not ox then
        read(function()
            local p=vec(v:K2_GetActorLocation())
            local sc=vec(v:GetActorScale3D())
            if p then
                local sx=math.abs(sc and sc.X or 1)
                local sy=math.abs(sc and sc.Y or 1)
                local sz=math.abs(sc and sc.Z or 1)
                ox,oy,oz=p.X,p.Y,p.Z
                ex,ey,ez=math.max(100,sx*100),math.max(100,sy*100),math.max(20,sz*100)
            end
        end)
    end
    return ox,oy,oz,ex,ey,ez
end
local function normMapKey(s)
    if type(s)~="string" or s=="" then return "" end
    s=s:gsub("\\","/"):match("([^/]+)$") or s
    s=s:gsub("%..*$","")
    return s:lower()
end
local function readCppWaterVolumes(b)
    if not io or not io.open then return nil end
    local f
    for _,p in ipairs(botFixFileCandidates("water_volumes.txt")) do
        f=io.open(p,"r")
        if f then break end
    end
    if not f then return nil end
    local hdr=f:read("*l")
    if not hdr or hdr=="" then f:close(); return nil end
    hdr=hdr:gsub("^\239\187\191","")
    local hdrMap=hdr:match("MAP=([^|\r\n]*)") or ""
    local hdrCnt=tonumber(hdr:match("COUNT=(%d+)"))
    local hdrRev=tonumber(hdr:match("REV=(%-?%d+)"))
    if hdrCnt==nil or hdrRev==nil then f:close(); return nil end
    local curMap=normMapKey(b and b.map or "")
    local fileMap=normMapKey(hdrMap)
    if fileMap~="" and curMap~="" and fileMap~=curMap then
        f:close()
        return nil
    end
    -- If same world and REV unchanged, reuse cached C++ table (even if COUNT==0, we still re-check header every 4s!)
    if b and b.waterSource=="cpp" and b.waterVolumesWorld==b.world and b.waterFileRev==hdrRev and b.waterVolumes then
        f:close()
        return b.waterVolumes,hdrRev,true
    end
    local vols={}
    local maxSpan=0
    local samples={}
    for line in f:lines() do
        if line and line~="" then
            local parts={}
            for tok in (line.."|"):gmatch("([^|\r\n]*)|") do parts[#parts+1]=tok end
            local cx,cy,cz=tonumber(parts[1]),tonumber(parts[2]),tonumber(parts[3])
            local ex,ey,ez=tonumber(parts[4]),tonumber(parts[5]),tonumber(parts[6])
            local ux,uy,vx,vy=tonumber(parts[7]),tonumber(parts[8]),tonumber(parts[9]),tonumber(parts[10])
            local topZ=tonumber(parts[11])
            local nm=parts[12] or ""
            if cx and cy and cz and ex and ey and ez and topZ and ex>=50 and ey>=50 then
                ux,uy=ux or 1,uy or 0
                vx,vy=vx or 0,vy or 1
                local ul=math.sqrt(ux*ux+uy*uy)
                if ul>0.001 then ux,uy=ux/ul,uy/ul else ux,uy=1,0 end
                local vl=math.sqrt(vx*vx+vy*vy)
                if vl>0.001 then vx,vy=vx/vl,vy/vl else vx,vy=-uy,ux end
                local isPlane=(ez<90)
                local padXY=isPlane and 85 or 120
                -- Reject submerged riverbeds beneath water surface (e.g. Carentan canal Z=-402 under topZ=100!)
                local padBelow=math.max(1800,ez+300)
                local aabbX=math.abs(ux)*(ex+padXY)+math.abs(vx)*(ey+padXY)
                local aabbY=math.abs(uy)*(ex+padXY)+math.abs(vy)*(ey+padXY)
                local span=math.max(ex,ey)*0.02
                if span>maxSpan then maxSpan=span end
                vols[#vols+1]={
                    obb=true,
                    cx=cx,cy=cy,cz=cz,ex=ex,ey=ey,ez=ez,
                    ux=ux,uy=uy,vx=vx,vy=vy,
                    padXY=padXY,padBelow=padBelow,
                    aabbX=aabbX,aabbY=aabbY,
                    minZ=cz-padBelow,maxZ=topZ+55,
                    topZ=topZ,name=nm
                }
                if #samples<5 then
                    samples[#samples+1]=("%s@Z=%.0f(%.0fx%.0fm)"):format(nm~="" and nm or "water",topZ,ex*0.02,ey*0.02)
                end
            end
        end
    end
    f:close()
    if b then
        local prevRev=b.waterFileRev
        local prevCnt=b.waterVolumes and #b.waterVolumes or -1
        b.waterVolumes=vols
        b.waterVolumesWorld=b.world
        b.waterFileRev=hdrRev
        b.waterSource="cpp"
        if prevRev~=hdrRev and #vols>0 then
            b.spawnCache={}
            b.targetDryGoal=nil
        end
        if prevRev~=hdrRev or prevCnt~=#vols then
            botFixLog(("WaterVolumes loaded from C++ map=%s count=%d rev=%d maxSpan=%.0fm sample=[%s]"):format(
                tostring(hdrMap~="" and hdrMap or (b.map or "?")),#vols,hdrRev,maxSpan,table.concat(samples,", ")))
        end
    end
    return vols,hdrRev,false
end
local function scanWaterVolumes(b)
    if not b then return {} end
    local tnow=(os and os.clock) and os.clock() or 0
    if b.waterVolumesWorld~=b.world then
        b.waterVolumes=nil
        b.waterVolumesWorld=b.world
        b.waterFileRev=nil
        b.waterSource=nil
        b.waterFileNextAt=0
        b.waterFallbackNextAt=0
    end
    -- 1. Primary: poll C++ <HLLBotFix>\water_volumes.txt automatically every 4s (or 1.5s while count==0 / not yet loaded)
    --    and reload immediately whenever REV changes; NEVER lock in count==0!
    if tnow>=(b.waterFileNextAt or 0) then
        local cppVols=readCppWaterVolumes(b)
        if cppVols~=nil then
            b.waterFileNextAt=tnow+((#cppVols>0) and 4.0 or 2.0)
            return b.waterVolumes
        end
        b.waterFileNextAt=tnow+((b.waterVolumes and #b.waterVolumes>0) and 4.0 or 1.5)
    elseif b.waterSource=="cpp" and b.waterVolumes then
        return b.waterVolumes
    end
    -- 2. Fallback: UE4 reflection scan when water_volumes.txt isn't ready yet; retries every 4s when count==0!
    if b.waterVolumes and #b.waterVolumes>0 and b.waterVolumesWorld==b.world then
        return b.waterVolumes
    end
    if tnow<(b.waterFallbackNextAt or 0) then
        return b.waterVolumes or {}
    end
    local vols={}
    local seen={}
    local samples={}
    local rawHits,noBounds=0,0
    local function tryAddWater(v,isPlane)
        if not liveObj(b,v) then return end
        local vk=id(v)
        if not vk or seen[vk] or vk:find("Default__",1,true) then return end
        local nm=short(v)
        local isW=false
        if not isPlane then
            isW=read(function() return v.bWaterVolume==true end,false)
            if not isW and hasWaterKeyword(nm) then isW=true end
        else
            if hasWaterKeyword(nm) then
                isW=true
            else
                local meshNm=read(function()
                    local smc=v.StaticMeshComponent
                    return obj(smc) and obj(smc.StaticMesh) and short(smc.StaticMesh) or ""
                end,"")
                if hasWaterKeyword(meshNm) then isW=true; nm=nm.."("..meshNm..")" end
            end
        end
        if not isW then return end
        seen[vk]=true
        rawHits=rawHits+1
        local ox,oy,oz,ex,ey,ez=extractActorBounds(b,v)
        if not ox then noBounds=noBounds+1; return end
        -- Skip tiny props (<2m across) but ALLOW giant map-wide water planes/volumes (Carentan/PHL/Utah)!
        if ex<100 or ey<100 then return end
        local topZ=oz+(ez or 0)
        local padBelow=math.max(1800,(ez or 0)+300)
        local padXY=isPlane and 85 or 140
        vols[#vols+1]={
            obb=true,
            cx=ox,cy=oy,cz=oz,ex=ex,ey=ey,ez=ez or 0,
            ux=1,uy=0,vx=0,vy=1,
            padXY=padXY,padBelow=padBelow,
            aabbX=ex+padXY,aabbY=ey+padXY,
            minX=ox-ex-padXY,maxX=ox+ex+padXY,
            minY=oy-ey-padXY,maxY=oy+ey+padXY,
            minZ=oz-padBelow,maxZ=topZ+55,
            topZ=topZ,name=nm
        }
        if #samples<5 then
            samples[#samples+1]=("%s@Z=%.0f(%.0fx%.0fm)"):format(nm,topZ,ex*0.02,ey*0.02)
        end
    end
    for _,clsName in ipairs({"PhysicsVolume","WaterVolume","Volume"}) do
        local list=read(function() return FindAllOf(clsName) end)
        if type(list)=="table" then
            for _,v in ipairs(list) do tryAddWater(v,false) end
        end
    end
    local meshes=read(function() return FindAllOf("StaticMeshActor") end)
    if type(meshes)=="table" then
        for _,v in ipairs(meshes) do tryAddWater(v,true) end
    end
    b.waterVolumes=vols
    b.waterVolumesWorld=b.world
    b.waterSource="fallback"
    b.waterFallbackNextAt=tnow+4.0
    if #vols>0 or not b.waterFallbackZeroLogged then
        if #vols==0 then b.waterFallbackZeroLogged=true end
        botFixLog(("WaterVolumes fallback scanned map=%s count=%d raw=%d noBounds=%d sample=[%s]"):format(
            tostring(b.map),#vols,rawHits,noBounds,table.concat(samples,", ")))
    end
    return vols
end
local function testPointInWaterVols(vols,pos,extraPadXY)
    local padAdd=extraPadXY or 0
    local bestTopZ=nil
    for i=1,#vols do
        local w=vols[i]
        if w.obb then
            if pos.Z>=w.minZ and pos.Z<=w.maxZ then
                local rx=pos.X-w.cx
                local ry=pos.Y-w.cy
                if math.abs(rx)<=w.aabbX+padAdd and math.abs(ry)<=w.aabbY+padAdd then
                    local du=rx*w.ux+ry*w.uy
                    local dv=rx*w.vx+ry*w.vy
                    if math.abs(du)<=(w.ex+w.padXY+padAdd) and math.abs(dv)<=(w.ey+w.padXY+padAdd) then
                        if not bestTopZ or w.topZ>bestTopZ then bestTopZ=w.topZ end
                    end
                end
            end
        else
            if pos.X>=w.minX-padAdd and pos.X<=w.maxX+padAdd and pos.Y>=w.minY-padAdd and pos.Y<=w.maxY+padAdd
                and pos.Z>=w.minZ and pos.Z<=w.maxZ then
                if not bestTopZ or w.topZ>bestTopZ then bestTopZ=w.topZ end
            end
        end
    end
    if bestTopZ~=nil then
        return true,bestTopZ,math.max(0,bestTopZ-pos.Z)
    end
    return false,nil,0
end
local function pointOverWaterVolXY(vols,x,y,extraPadXY)
    local padAdd=extraPadXY or 0
    local bestTopZ=nil
    for i=1,#vols do
        local w=vols[i]
        if w.obb then
            local rx=x-w.cx
            local ry=y-w.cy
            if math.abs(rx)<=w.aabbX+padAdd and math.abs(ry)<=w.aabbY+padAdd then
                local du=rx*w.ux+ry*w.uy
                local dv=rx*w.vx+ry*w.vy
                if math.abs(du)<=(w.ex+w.padXY+padAdd) and math.abs(dv)<=(w.ey+w.padXY+padAdd) then
                    if not bestTopZ or w.topZ>bestTopZ then bestTopZ=w.topZ end
                end
            end
        else
            if x>=w.minX-padAdd and x<=w.maxX+padAdd and y>=w.minY-padAdd and y<=w.maxY+padAdd then
                if not bestTopZ or w.topZ>bestTopZ then bestTopZ=w.topZ end
            end
        end
    end
    return bestTopZ~=nil,bestTopZ
end
local function nearestWaterInfo(vols,x,y)
    local bestD=1e9
    local nearTopZ=nil
    for i=1,#vols do
        local w=vols[i]
        local d
        if w.obb then
            local rx=x-w.cx
            local ry=y-w.cy
            local du=math.abs(rx*w.ux+ry*w.uy)-w.ex
            local dv=math.abs(rx*w.vx+ry*w.vy)-w.ey
            local dx=du>0 and du or 0
            local dy=dv>0 and dv or 0
            d=math.sqrt(dx*dx+dy*dy)
        else
            local cx=(w.minX+w.maxX)*0.5
            local cy=(w.minY+w.maxY)*0.5
            local ex=(w.maxX-w.minX)*0.5
            local ey=(w.maxY-w.minY)*0.5
            local dx=math.max(0,math.abs(x-cx)-ex)
            local dy=math.max(0,math.abs(y-cy)-ey)
            d=math.sqrt(dx*dx+dy*dy)
        end
        if d<bestD then
            bestD=d
            nearTopZ=w.topZ
        elseif d<=bestD+150 and w.topZ and (not nearTopZ or w.topZ>nearTopZ) then
            nearTopZ=w.topZ
        end
    end
    return bestD,nearTopZ
end
local function isWaterSplitArea(b,x,y,radiusCm)
    local vols=scanWaterVolumes(b)
    if #vols==0 then return false end
    local d=nearestWaterInfo(vols,x,y)
    return d<=((radiusCm or 3500)+5000)
end
local function corridorHasWaterVols(b,a,g,padCm)
    local vols=scanWaterVolumes(b)
    if #vols==0 or not a or not g then return false end
    local pad=padCm or 8000
    local minX=math.min(a.X,g.X)-pad
    local maxX=math.max(a.X,g.X)+pad
    local minY=math.min(a.Y,g.Y)-pad
    local maxY=math.max(a.Y,g.Y)+pad
    for i=1,#vols do
        local w=vols[i]
        local wx0=w.obb and (w.cx-w.aabbX) or w.minX
        local wx1=w.obb and (w.cx+w.aabbX) or w.maxX
        local wy0=w.obb and (w.cy-w.aabbY) or w.minY
        local wy1=w.obb and (w.cy+w.aabbY) or w.maxY
        if wx1>=minX and wx0<=maxX and wy1>=minY and wy0<=maxY then
            return true
        end
    end
    return false
end
local function isLandscapeSurface(actor,part)
    if obj(actor) then
        if kind(actor,"/Script/Landscape.LandscapeProxy") or kind(actor,"/Script/Landscape.Landscape") then
            return true
        end
    end
    if obj(part) then
        if kind(part,"/Script/Landscape.LandscapeHeightfieldCollisionComponent")
            or kind(part,"/Script/Landscape.LandscapeComponent") then
            return true
        end
    end
    local nm=(short(actor).."/"..short(part)):lower()
    return nm:find("landscape",1,true)~=nil
end
local function isPointUnderwater(b,ctx,pos,extraPadXY,skipTrace)
    if not pos then return true,0,999 end
    -- Utah Beach submerged seabed guard
    if b.map and b.map:find("utahbeach",1,true) and pos.Z<-3720 then return true,-3720,-3720-pos.Z end
    -- 1. Cached C++ exact 2D OBB (or UE4 fallback) Water Volume containment check (0 raycasts!)
    local vols=scanWaterVolumes(b)
    local hitObb,topZ,depthCm=testPointInWaterVols(vols,pos,extraPadXY)
    if hitObb then return true,topZ,depthCm end
    -- 2. HLL native HLLWaterVolumeOverlap profile trace + Visibility-channel water-plane check
    if not skipTrace and obj(b.sys) and obj(ctx) then
        local profOut={}
        b.queries=b.queries+1
        local hitWaterProf=read(function()
            return b.sys:LineTraceSingleByProfile(ctx,step(pos,0,0,1800),step(pos,0,0,-40),FName("HLLWaterVolumeOverlap"),false,{},0,profOut,true,clearColor,clearColor,0)
        end,false)
        if hitWaterProf then
            local wp=vec(profOut.ImpactPoint) or vec(profOut.Location)
            local wComp=resolveHitRef(profOut.Component)
            local wAct=resolveHitRef(profOut.Actor) or (wComp and read(function() return wComp:GetOwner() end))
            if wp and wp.Z>=(pos.Z-20) and not isLandscapeSurface(wAct,wComp)
                and (hasWaterKeyword(short(wAct)) or hasWaterKeyword(short(wComp))) then
                return true,wp.Z,math.max(0,wp.Z-pos.Z)
            end
        end
        local out={}
        b.queries=b.queries+1
        if b.sys:LineTraceSingle(ctx,step(pos,0,0,500),step(pos,0,0,-25),b.traceChannel or 0,false,{},0,out,true,clearColor,clearColor,0) then
            local wp=vec(out.ImpactPoint) or vec(out.Location)
            local wComp=resolveHitRef(out.Component)
            local wAct=resolveHitRef(out.Actor) or (wComp and read(function() return wComp:GetOwner() end))
            if wp and wp.Z>=(pos.Z-20) and not isLandscapeSurface(wAct,wComp)
                and (hasWaterKeyword(short(wAct)) or hasWaterKeyword(short(wComp))) then
                return true,wp.Z,math.max(0,wp.Z-pos.Z)
            end
        end
    end
    return false,nil,0
end
-- Checks center pos AND a 4-way 4.5m halo (N/S/E/W) for water, including ground-projected drop-offs into canal water!
local function isPointOrHaloUnderwater(b,ctx,pos,haloDistCm)
    if not pos then return true,0,999 end
    local inW,topZ,depth=isPointUnderwater(b,ctx,pos,0,false)
    if inW then return true,topZ,depth end
    local hDist=haloDistCm or 450
    local vols=scanWaterVolumes(b)
    local hasVols=(#vols>0)
    local dirs={{hDist,0},{-hDist,0},{0,hDist},{0,-hDist}}
    for i=1,4 do
        local hx,hy=pos.X+dirs[i][1],pos.Y+dirs[i][2]
        local hPos=v3(hx,hy,pos.Z)
        local w1,tz1,d1=isPointUnderwater(b,ctx,hPos,0,hasVols)
        if w1 then return true,tz1,d1 end
        -- If halo XY overlaps a water volume (e.g. embankment lip overhanging canal), verify actual ground Z isn't submerged!
        if hasVols then
            local overXY,vTopZ=pointOverWaterVolXY(vols,hx,hy,0)
            if overXY then
                if obj(b.sys) and obj(ctx) then
                    local hOut={}
                    b.queries=b.queries+1
                    local hit=b.sys:LineTraceSingle(ctx,v3(hx,hy,pos.Z+1200),v3(hx,hy,pos.Z-2500),b.traceChannel or 0,false,{},0,hOut,true,clearColor,clearColor,0)
                    local gp=hit and (vec(hOut.ImpactPoint) or vec(hOut.Location)) or nil
                    if gp then
                        local w2,tz2,d2=testPointInWaterVols(vols,gp,0)
                        if w2 then return true,tz2,d2 end
                    elseif vTopZ and pos.Z<=vTopZ+150 then
                        return true,vTopZ,math.max(0,vTopZ-pos.Z)
                    end
                elseif vTopZ and pos.Z<=vTopZ+120 then
                    return true,vTopZ,math.max(0,vTopZ-pos.Z)
                end
            end
        end
    end
    return false,nil,0
end
-- Fast Lua segment water-blocking check (15m steps across 15%..85% of a->g against OBB water volumes)
local function isSegmentWaterBlockedLua(b,ctx,a,g)
    if not a or not g then return false end
    local vols=scanWaterVolumes(b)
    if #vols==0 then return false end
    local segLen=dist(a,g)
    if segLen<2500 then return false end
    local nSteps=math.max(3,math.min(28,math.floor((segLen*0.70)/1500)+1))
    local consec=0
    local deepHits=0
    local tracesUsed=0
    for i=0,nSteps do
        local t=0.15+(0.70*i/nSteps)
        local sx=a.X+(g.X-a.X)*t
        local sy=a.Y+(g.Y-a.Y)*t
        local overXY,topZ=pointOverWaterVolXY(vols,sx,sy,-25)
        if overXY and topZ then
            local isDeep=false
            local isBridge=false
            if obj(b.sys) and obj(ctx) and tracesUsed<6 then
                tracesUsed=tracesUsed+1
                local out={}
                b.queries=b.queries+1
                if b.sys:LineTraceSingle(ctx,v3(sx,sy,topZ+2500),v3(sx,sy,topZ-2500),b.traceChannel or 0,false,{},0,out,true,clearColor,clearColor,0) then
                    local gp=vec(out.ImpactPoint) or vec(out.Location)
                    if gp then
                        if gp.Z>topZ+60 then
                            isBridge=true
                        elseif (topZ-gp.Z)>95 then
                            isDeep=true
                        end
                    end
                end
            end
            if not isBridge then
                consec=consec+1
                if isDeep then deepHits=deepHits+1 end
                if deepHits>=1 or consec>=2 then return true end
            else
                consec=0
            end
        else
            consec=0
        end
    end
    return false
end
-- Native HLL Map Grid Bounds, Sector Permissions & TurnBackAreas loader (<HLLBotFix>\map_bounds.txt + CachedMapMeta).
-- Mirrors AShooterGameState::GetSectorIndexAtLocation (0xB5CA90), AShooterGameMode::IsSectorAllowedForTeam (0xB3A820),
-- and AShooterGameMode::TurnBackAreas (0xB3A690) so edge-strongpoint GRs NEVER spawn outside the playable map!
local function scanNativeMapBounds(b,force)
    if not b then return end
    if b.mapBoundsWorld~=b.world then
        b.mapBoundsWorld=b.world
        b.nativeGrid=nil
        b.nativeSectors=nil
        b.turnBackBoxes=nil
        b.mapBoundsRev=nil
        b.mapBoundsPollAt=0
        b.bounds=nil; b.boundsWorld=nil
        b.rawPlayBounds=nil; b.rawPlayBoundsWorld=nil
    end
    local now=(os and os.clock) and os.clock() or 0
    if not force and b.mapBoundsPollAt and now<b.mapBoundsPollAt then return end
    b.mapBoundsPollAt=now+2.5
    if not io or not io.open then return end
    local lines
    for _,p in ipairs(botFixFileCandidates("map_bounds.txt")) do
        local f=io.open(p,"r")
        if f then
            lines={}
            for ln in f:lines() do lines[#lines+1]=ln end
            f:close()
            break
        end
    end
    if not lines or #lines==0 then return end
    local hdr=lines[1]:gsub("^\239\187\191","")
    local hp={}
    for tok in (hdr.."|"):gmatch("([^|\r\n]*)|") do hp[#hp+1]=tok end
    if hp[1]~="GRID" then return end
    local rev=tonumber(hp[2])
    if not rev then return end
    if b.mapBoundsRev==rev and b.nativeGrid~=nil then return end
    local valid=(tonumber(hp[3])==1)
    local ox,oy,mx,my=tonumber(hp[4]),tonumber(hp[5]),tonumber(hp[6]),tonumber(hp[7])
    local mw,mh=tonumber(hp[8]),tonumber(hp[9])
    local sw,sh=tonumber(hp[10]),tonumber(hp[11])
    local nSec=tonumber(hp[12]) or 0
    local grid
    if valid and ox and oy and mx and my and mw and mh and sw and sh and mw>=1 and mh>=1 and sw>5000 and sh>5000 then
        grid={valid=true,originX=ox,originY=oy,maxX=mx,maxY=my,mapW=math.floor(mw),mapH=math.floor(mh),secW=sw,secH=sh,numSectors=math.floor(nSec)}
    end
    local tbs={}
    local secs={}
    for i=2,#lines do
        local ln=lines[i]
        local parts={}
        for tok in (ln.."|"):gmatch("([^|\r\n]*)|") do parts[#parts+1]=tok end
        if parts[1]=="TB" then
            local mask=tonumber(parts[2])
            local x0,x1,y0,y1=tonumber(parts[3]),tonumber(parts[4]),tonumber(parts[5]),tonumber(parts[6])
            local z0,z1=tonumber(parts[7]),tonumber(parts[8])
            if mask and x0 and x1 and y0 and y1 then
                tbs[#tbs+1]={mask=math.floor(mask),minX=x0,maxX=x1,minY=y0,maxY=y1,minZ=z0 or -1e9,maxZ=z1 or 1e9}
            end
        elseif parts[1]=="SEC" then
            local idx=tonumber(parts[2])
            local own=tonumber(parts[3]) or 0
            local rest=tonumber(parts[4]) or 0
            local inp=tonumber(parts[5]) or 0
            if idx then
                secs[math.floor(idx)]={owner=math.floor(own),restricted=(rest~=0),inPlay=(inp~=0)}
            end
        end
    end
    b.mapBoundsRev=rev
    b.nativeGrid=grid
    b.nativeSectors=secs
    b.turnBackBoxes=tbs
    -- Invalidate cached map bounds so computePlayableMapBounds rebuilds with fresh native grid + TurnBackAreas!
    b.bounds=nil; b.boundsWorld=nil
    b.rawPlayBounds=nil; b.rawPlayBoundsWorld=nil
end

local function trimOuterTurnBackStripsLua(minX,maxX,minY,maxY,tbs)
    if not tbs or #tbs==0 then return minX,maxX,minY,maxY end
    local fullW=maxX-minX
    local fullH=maxY-minY
    if fullW<20000 or fullH<20000 then return minX,maxX,minY,maxY end
    for _,tb in ipairs(tbs) do
        local mask=tb.mask or 0
        -- Trim only map-wide TurnBack strips affecting at least one combat team (bits 1 or 2)
        if (mask & 6)~=0 then
            local tbW=tb.maxX-tb.minX
            local tbH=tb.maxY-tb.minY
            if tbW>=fullW*0.78 and tbH<fullH*0.65 then
                if tb.minY<=minY+2500 and tb.maxY>minY and tb.maxY<maxY-15000 then
                    minY=tb.maxY
                elseif tb.maxY>=maxY-2500 and tb.minY<maxY and tb.minY>minY+15000 then
                    maxY=tb.minY
                end
            end
            if tbH>=fullH*0.78 and tbW<fullW*0.65 then
                if tb.minX<=minX+2500 and tb.maxX>minX and tb.maxX<maxX-15000 then
                    minX=tb.maxX
                elseif tb.maxX>=maxX-2500 and tb.minX<maxX and tb.minX>minX+15000 then
                    maxX=tb.minX
                end
            end
        end
    end
    return minX,maxX,minY,maxY
end

local function computePlayableMapBounds(b)
    if not b then return nil,nil end
    scanNativeMapBounds(b)
    if b.bounds and b.rawPlayBounds and b.boundsWorld==b.world and b.rawPlayBoundsWorld==b.world then
        return b.bounds,b.rawPlayBounds
    end
    local st=b.state
    local rawMinX,rawMaxX,rawMinY,rawMaxY
    local srcTag="fallback"
    local grid=b.nativeGrid
    -- Path A1: Exact native UMapMeta grid exported by C++ HLLBotFix (includes WorldOriginOffset!)
    if grid and grid.valid then
        rawMinX,rawMaxX=grid.originX,grid.maxX
        rawMinY,rawMaxY=grid.originY,grid.maxY
        srcTag="cpp_grid"
    elseif obj(st) then
        -- Path A2: Direct UE4SS read of CachedMapMeta (GetMapCentre + GetMapWidth/Height + GetSectorWidth/Height)
        -- NEVER uses strongpoint-overridden s.WorldLocation2D +- hx, which pushed edge strongpoints up to 150m OOB!
        read(function()
            local meta=st.CachedMapMeta
            if obj(meta) then
                local c=meta:GetMapCentre()
                local mw=meta:GetMapWidth()
                local mh=meta:GetMapHeight()
                local sw=meta:GetSectorWidth()
                local sh=meta:GetSectorHeight()
                if c and type(c.X)=="number" and type(c.Y)=="number"
                    and type(mw)=="number" and mw>=1 and mw<=32
                    and type(mh)=="number" and mh>=1 and mh<=32
                    and type(sw)=="number" and sw>5000 and sw<200000
                    and type(sh)=="number" and sh>5000 and sh<200000 then
                    local ox=c.X-0.5*mw*sw
                    local oy=c.Y-0.5*mh*sh
                    rawMinX=ox; rawMaxX=ox+mw*sw
                    rawMinY=oy; rawMaxY=oy+mh*sh
                    local nSec=nitems(st.m_sectors,128)
                    b.nativeGrid={valid=true,originX=ox,originY=oy,maxX=rawMaxX,maxY=rawMaxY,mapW=math.floor(mw),mapH=math.floor(mh),secW=sw,secH=sh,numSectors=nSec}
                    srcTag="lua_meta"
                end
            end
        end)
    end
    -- Path B: Pure fallback when CachedMapMeta grid is unavailable (e.g. non-standard test maps)
    -- Prefer non-booster-overridden sector centers so edge strongpoints still cannot blow outer bounds!
    if not rawMinX and obj(st) then
        local cleanXs,cleanYs={},{}
        local inPlayXs,inPlayYs={},{}
        local xs,ys={},{}
        local allXs,allYs={},{}
        local metaW,metaH
        read(function()
            local meta=st.CachedMapMeta
            if obj(meta) then
                local mw=meta:GetSectorWidth()
                local mh=meta:GetSectorHeight()
                if type(mw)=="number" and mw>10000 and mw<100000 then metaW=mw end
                if type(mh)=="number" and mh>10000 and mh<100000 then metaH=mh end
            end
        end)
        read(function()
            local a=st.m_sectors
            local axHQ=st.AxisHQSectorIndex
            local alHQ=st.AlliedHQSectorIndex
            for i=1,nitems(a,128) do
                local s=a[i]
                local xy=s.WorldLocation2D
                if xy and type(xy.X)=="number" and type(xy.Y)=="number" and (math.abs(xy.X)>1 or math.abs(xy.Y)>1) then
                    allXs[#allXs+1]=xy.X; allYs[#allYs+1]=xy.Y
                    local k=s.SectorIndex
                    local hasB=read(function() local bs=s.CaptureBoosters; return nitems(bs,16)>0 end,false)
                    local isOver=read(function() return s.bLocationOverridenByCaptureBooster==true end,false)
                    local isPlayableSec=(k~=axHQ and k~=alHQ) or s.bInPlay or hasB or s.bCanBeCapturedByAxisTeam or s.bCanBeCapturedByAlliedTeam
                    if not isOver then
                        cleanXs[#cleanXs+1]=xy.X; cleanYs[#cleanYs+1]=xy.Y
                    end
                    if isPlayableSec then
                        xs[#xs+1]=xy.X; ys[#ys+1]=xy.Y
                        if s.bInPlay then
                            inPlayXs[#inPlayXs+1]=xy.X; inPlayYs[#inPlayYs+1]=xy.Y
                        end
                    end
                end
            end
        end)
        if #cleanXs>=3 then xs=cleanXs; ys=cleanYs
        elseif #inPlayXs>=3 then xs=inPlayXs; ys=inPlayYs
        elseif #xs<3 then xs=allXs; ys=allYs end
        if #xs<2 then
            for _,h in ipairs(b.bays or {}) do
                if h and h.at then xs[#xs+1]=h.at.X; ys[#ys+1]=h.at.Y end
            end
        end
        if #xs<2 then return nil,nil end
        local function span(list,metaStep)
            table.sort(list)
            local step=metaStep
            if not step then
                for i=2,#list do
                    local d=list[i]-list[i-1]
                    if d>=15000 and d<=60000 and (not step or d<step) then step=d end
                end
            end
            return list[1],list[#list],(step or 39680)*0.5
        end
        local x0,x1,hx=span(xs,metaW)
        local y0,y1,hy=span(ys,metaH)
        rawMinX,rawMaxX=x0-hx,x1+hx
        rawMinY,rawMaxY=y0-hy,y1+hy
        srcTag="sector_fallback"
    end
    if not rawMinX then return nil,nil end
    -- Fallback TurnBackAreas scan via UE4SS reflection if C++ map_bounds.txt hasn't arrived yet
    if (not b.turnBackBoxes or #b.turnBackBoxes==0) and obj(b.gm) then
        local luaTbs={}
        read(function()
            local arr=b.gm.TurnBackAreas
            for i=1,nitems(arr,64) do
                local vol=arr[i]
                if obj(vol) then
                    local nm=short(vol):lower()
                    if not nm:find("warmup",1,true) then
                        local ox,oy,oz,ex,ey,ez=extractActorBounds(b,vol)
                        if ox and ex and ey and ex>=50 and ey>=50 then
                            luaTbs[#luaTbs+1]={mask=6,minX=ox-ex,maxX=ox+ex,minY=oy-ey,maxY=oy+ey,minZ=oz-(ez or 50000),maxZ=oz+(ez or 50000)}
                        end
                    end
                end
            end
        end)
        if #luaTbs>0 then b.turnBackBoxes=luaTbs end
    end
    -- Trim full-width/full-height outer TurnBackAreas strips (e.g. Omaha Beach top/bottom greyed rows, Skirmish borders)
    rawMinX,rawMaxX,rawMinY,rawMaxY=trimOuterTurnBackStripsLua(rawMinX,rawMaxX,rawMinY,rawMaxY,b.turnBackBoxes)
    b.rawPlayBounds={minX=rawMinX,maxX=rawMaxX,minY=rawMinY,maxY=rawMaxY}
    b.rawPlayBoundsWorld=b.world
    local m=math.min(3500,math.max(0,(rawMaxX-rawMinX)*0.18),math.max(0,(rawMaxY-rawMinY)*0.18))
    b.bounds={minX=rawMinX+m,maxX=rawMaxX-m,minY=rawMinY+m,maxY=rawMaxY-m}
    b.boundsWorld=b.world
    local nTb=(b.turnBackBoxes and #b.turnBackBoxes or 0)
    note(("map bounds [%s tb=%d] X[%.0f,%.0f] Y[%.0f,%.0f] (raw X[%.0f,%.0f] Y[%.0f,%.0f])"):format(
        srcTag,nTb,b.bounds.minX,b.bounds.maxX,b.bounds.minY,b.bounds.maxY,
        rawMinX,rawMaxX,rawMinY,rawMaxY))
    return b.bounds,b.rawPlayBounds
end

-- Hard playable-boundary + spawn-ring + sector-permission + TurnBackArea gate for ALL System GRs.
-- marginCm defaults to 2000 (20m) for outer/flank/rear GRs and 1500 (15m) for black-circle [def] GRs,
-- guaranteeing that EVERY bot spawning on the 6..10m GR spawn ring stays 100% inside the playable area!
local function isSafePlayableGRPos(b,team,x,y,marginCm)
    if not b or type(x)~="number" or type(y)~="number" then return false,"nan" end
    local _,raw=computePlayableMapBounds(b)
    local m=marginCm or 2000
    if raw then
        local safeM=math.min(m,math.max(0,(raw.maxX-raw.minX)*0.20),math.max(0,(raw.maxY-raw.minY)*0.20))
        if x<raw.minX+safeM or x>raw.maxX-safeM or y<raw.minY+safeM or y>raw.maxY-safeM then
            return false,"map_edge"
        end
    end
    local g=b.nativeGrid
    local t=math.floor(team or 0)
    if g and g.valid then
        local probes={{x,y},{x+m,y},{x-m,y},{x,y+m},{x,y-m}}
        local secs=b.nativeSectors
        local nSec=g.numSectors or 0
        for _,pt in ipairs(probes) do
            local gx=(pt[1]-g.originX)/g.secW
            local gy=(pt[2]-g.originY)/g.secH
            if gx<0 or gy<0 or gx>=g.mapW or gy>=g.mapH then
                return false,"grid_oob"
            end
            local idx=math.floor(gy)*g.mapW+math.floor(gx)
            if nSec>0 and idx>=nSec then
                return false,"sector_oob"
            end
            if secs then
                local sc=secs[idx]
                if sc and sc.restricted and (t==0 or sc.owner~=t) then
                    return false,"sector_locked"
                end
            end
        end
    end
    local tbs=b.turnBackBoxes
    if tbs and #tbs>0 then
        local bit=(t==1 or t==2) and (1<<t) or 6
        for _,tb in ipairs(tbs) do
            if ((tb.mask or 0) & bit)~=0 then
                if x>=tb.minX-m and x<=tb.maxX+m and y>=tb.minY-m and y<=tb.maxY+m then
                    return false,"turnback"
                end
            end
        end
    end
    return true,nil
end

-- Async non-blocking IPC with C++ HLLBotFix (<HLLBotFix>\gr_site_req.txt / gr_site_res.txt)
local function getGrSiteIpc(b)
    if not b.grSiteIpc then
        local baseSeq=((os and os.time) and ((os.time()%10000)*1000) or 1000)+1
        b.grSiteIpc={seq=baseSeq,inflight=nil,results={},cppAvailable=nil,timeouts=0,retryCppAt=0}
    end
    return b.grSiteIpc
end
local function evalGrSiteFallback(b,ctx,pos,goalPos,team)
    local okB=isSafePlayableGRPos(b,team or 0,pos.X,pos.Y,1500)
    local inW,topZ,depth=isPointOrHaloUnderwater(b,ctx,pos,450)
    local segBlk=(not inW) and isSegmentWaterBlockedLua(b,ctx,pos,goalPos) or false
    return {
        inWater=inW and 1 or 0,
        waterDepthCm=depth or 0,
        waterTopZ=topZ or -99999,
        navConnected=segBlk and 0 or 1,
        straightWaterBlocked=segBlk and 1 or 0,
        outOfBounds=okB and 0 or 1,
        fromCpp=false
    }
end
local function pollGrSiteIpc(b,now)
    local ipc=getGrSiteIpc(b)
    local inf=ipc.inflight
    if not inf then return end
    local resLine
    if io and io.open then
        for _,p in ipairs(botFixFileCandidates("gr_site_res.txt")) do
            local f=io.open(p,"r")
            if f then
                resLine=f:read("*l")
                f:close()
                break
            end
        end
    end
    if resLine and resLine~="" then
        resLine=resLine:gsub("^\239\187\191","")
        local parts={}
        for tok in (resLine.."|"):gmatch("([^|\r\n]*)|") do parts[#parts+1]=tok end
        local rSeq=tonumber(parts[1])
        if rSeq and rSeq==inf.seq then
            ipc.results[inf.slotKey]={
                seq=rSeq,
                pos=inf.pos,
                goal=inf.goal,
                inWater=tonumber(parts[2]) or 0,
                waterDepthCm=tonumber(parts[3]) or 0,
                waterTopZ=tonumber(parts[4]) or -99999,
                navConnected=tonumber(parts[5]) or 0,
                straightWaterBlocked=tonumber(parts[6]) or 0,
                outOfBounds=tonumber(parts[7]) or 0,
                fromCpp=true,
                at=now
            }
            ipc.inflight=nil
            ipc.cppAvailable=true
            ipc.timeouts=0
            return
        end
    end
    if (now-(inf.sentAt or now))>=0.75 then
        local fb=evalGrSiteFallback(b,b.gm,inf.pos,inf.goal,inf.team)
        fb.seq=inf.seq; fb.pos=inf.pos; fb.goal=inf.goal; fb.at=now
        ipc.results[inf.slotKey]=fb
        ipc.inflight=nil
        ipc.timeouts=(ipc.timeouts or 0)+1
        if ipc.timeouts>=3 then
            ipc.cppAvailable=false
            ipc.retryCppAt=now+15.0
        end
    end
end
local function requestGrSiteCheck(b,ctx,slotKey,pos,goalPos,now,purpose,team)
    local ipc=getGrSiteIpc(b)
    local cached=ipc.results[slotKey]
    if cached and cached.pos and cached.goal and dist(cached.pos,pos)<40 and dist(cached.goal,goalPos)<80 then
        return "ready",cached
    end
    if ipc.cppAvailable==false and now<(ipc.retryCppAt or 0) then
        local fb=evalGrSiteFallback(b,ctx,pos,goalPos,team)
        fb.pos=pos; fb.goal=goalPos; fb.at=now
        ipc.results[slotKey]=fb
        return "ready",fb
    end
    if ipc.inflight then
        if ipc.inflight.slotKey==slotKey then return "pending",nil end
        return "busy",nil
    end
    local d=findBotFixDir()
    if not d or not io or not io.open then
        local fb=evalGrSiteFallback(b,ctx,pos,goalPos,team)
        fb.pos=pos; fb.goal=goalPos; fb.at=now
        ipc.results[slotKey]=fb
        return "ready",fb
    end
    ipc.seq=(ipc.seq or 1000)+1
    local seq=ipc.seq
    local reqTeam=math.floor(team or 0)
    local wrote=false
    pcall(function()
        local f=io.open(d.."gr_site_req.txt","w")
        if f then
            f:write(("%d|%.1f|%.1f|%.1f|%.1f|%.1f|%.1f|%d\n"):format(
                seq,pos.X,pos.Y,pos.Z,goalPos.X,goalPos.Y,goalPos.Z,reqTeam))
            f:flush()
            f:close()
            wrote=true
        end
    end)
    if not wrote then
        local fb=evalGrSiteFallback(b,ctx,pos,goalPos,team)
        fb.pos=pos; fb.goal=goalPos; fb.at=now
        ipc.results[slotKey]=fb
        return "ready",fb
    end
    ipc.inflight={seq=seq,slotKey=slotKey,pos=pos,goal=goalPos,sentAt=now,purpose=purpose,team=reqTeam}
    return "pending",nil
end
local function isBadOrRoofSurface(b,ctx,pos,actor,part,allowRoad,allowBridge)
    local isLand=isLandscapeSurface(actor,part)
    if isPointUnderwater(b,ctx,pos) then return true,"water" end
    if isLand then return false,nil end
    local name=(short(actor).."/"..short(part)):lower()
    if name=="-/-" then return true,"unknown" end
    for _,k in ipairs(_badSurfaceTokens) do
        local skipTok=(allowRoad and k=="road") or (allowBridge and (k=="bridge" or k=="road" or k=="train" or k=="truss" or k=="wall"))
        if not skipTok and name:find(k,1,true) then
            return true,"tok:"..k
        end
    end
    -- Universal structural roof/balcony/overhang test: trace downward from pos.Z-45 ignoring hit actor!
    -- If real ground / floor exists >=140cm underneath this non-Landscape mesh, it is a ROOF or elevated deck!
    -- (Skipped ONLY when allowBridge==true on a verified dry bridge deck such as Remagen Ludendorff Bridge.)
    if not allowBridge and obj(b.sys) and obj(ctx) then
        local ign={}
        if obj(actor) then ign[1]=actor end
        local subOut={}
        b.queries=b.queries+1
        if b.sys:LineTraceSingle(ctx,step(pos,0,0,-45),step(pos,0,0,-2600),b.traceChannel or 0,false,ign,0,subOut,true,clearColor,clearColor,0) then
            local subPt=vec(subOut.ImpactPoint) or vec(subOut.Location)
            if subPt and (pos.Z-subPt.Z)>=140 then
                return true,"roof_void"
            end
        end
    end
    return false,nil
end

local function ground(b,o,p,up,down)
    if b.noHeight then return end
    local hit,at,nz,_,out=trace(b,o,step(p,0,0,up),step(p,0,0,-down))
    if hit==nil or (hit and not at) then
        b.noHeight=true
        once(b,"noGround","terrain hit point unavailable; using HQ fallback")
        return
    end
    if hit and at and dist(at,p)<6 then
        if nz and nz>0 and nz<.68 then return nil end
        local hitComp=out and resolveHitRef(out.Component) or nil
        local hitActor=(out and resolveHitRef(out.Actor)) or (hitComp and read(function() return hitComp:GetOwner() end)) or nil
        return step(at,0,0,99),hitActor,hitComp
    end
end
local function landingAt(b,h,near)
    local p=h.at
    if b.floorProbe==nil then b.floorProbe={} end
    local guide=b.floorProbe[h.key]
    if not guide then
        guide={offset=110}
        local details=""
        if not b.noHeight then
            for channel=0,1 do
                local hit,at,nz=trace(b,h.actor,step(near,0,0,12500),step(near,0,0,-35000),false,channel)
                details=details..(" ch%s=%s z=%s nz=%s"):format(channel,tostring(hit),tostring(at and at.Z),tostring(nz))
                if hit and at and dist(near,at)<6 and math.abs(at.Z-near.Z)<34000 and (not nz or nz==0 or nz>=.62) then
                    guide.offset=at.Z+99-near.Z;guide.measured=true;b.traceChannel=channel
                    break
                end
            end
        end
        if not guide.measured and b.sampleZ then
            guide.offset=b.sampleZ-h.at.Z+165
            guide.drop=true
        end
        b.floorProbe[h.key]=guide
        note(("base %s t=%d anchor=%.0f,%.0f,%.0f%s placement=%s"):format(short(h.actor),
            h.actor.m_OwningTeam,p.X,p.Y,p.Z,details,guide.measured and "surface" or "HQ collision"))
    end
    if guide.measured then return ground(b,h.actor,step(near,0,0,guide.offset),110,390) end
    return step(near,0,0,guide.offset)
end
local function poseDistance(a,b)
    if not a or not b then return -1 end
    return math.sqrt((a.X-b.X)^2+(a.Y-b.Y)^2+(a.Z-b.Z)^2)
end

local function mapWeapon(team,name,b)
    return effectiveFactionInfo(b,team,name).weapon
end
local function isSkirmishMapName(map)
    if type(map)~="string" then return false end
    local low=map:lower()
    return low:find("_skirmish",1,true)~=nil or low:find("_skm",1,true)~=nil
        or low:find("_control",1,true)~=nil or low:find("_conquest",1,true)~=nil
end
local function isPreplacedHQ(map,h)
    if not obj(h) then return false end
    if read(function() return kind(h,"/Game/Blueprints/Spawns/PreplacedSpawn.PreplacedSpawn_C") end,false) then
        return true
    end
    if isSkirmishMapName(map) then
        local nm=short(h):lower()
        if nm:find("preplaced",1,true) then return true end
    end
    return false
end
local function getBases(st,map)
    local seen,all={},{{},{}}
    local function add(h)
        if not kind(h,"/Script/HLL.BaseLineSectorSpawn") and not isPreplacedHQ(map,h) then return end
        local team=h.m_OwningTeam
        if not all[team] or seen[id(h)] then return end
        seen[id(h)]=true
        if h:IsSpawningBlocked() then return end
        local p=loc(h)
        if not p then return end
        all[team][#all[team]+1]={key=id(h),actor=h,at=p}
    end
    local list=st.RegisteredSpawns
    for i=1,nitems(list,1024) do add(list[i]) end
    if #all[1]==0 or #all[2]==0 then
        local function collect(cls)
            for _,h in ipairs(FindAllOf(cls) or {}) do
                if obj(h) and same(h:GetWorld(),st:GetWorld()) then add(h) end
            end
        end
        collect("BaseLineSectorSpawn_C")
        if isSkirmishMapName(map) then collect("PreplacedSpawn_C") end
    end
    return all
end
local function sectorRowKey(s)
    local ord=read(function() return s.Order end,0) or 0
    local fl=read(function() return s.FrontlineIndex end)
    if type(fl)=="number" and fl>=0 and fl<16 and ord>=fl*10 and ord<fl*10+10 then
        return fl
    end
    return ord
end
local function captureRows(st)
    local out={}
    local a=st.m_sectors
    local nSec=read(function() return nitems(a,128) end,0) or 0
    if nSec==0 then return out end
    local gmType=read(function() return st.GameModeType end,0)
    local ignoreSectors=read(function() return st.bIgnoreSectors==true end,false)
    local isSkirmishLike=(gmType==7 or gmType==8 or ignoreSectors)
    local boostedOut,neutralOut={},{}
    for i=1,nSec do
        local s=a[i]
        local k=s.SectorIndex
        local hasBooster=read(function() local bs=s.CaptureBoosters; return nitems(bs,16)>0 end,false)
        local canA=s.bCanBeCapturedByAxisTeam==true
        local canB=s.bCanBeCapturedByAlliedTeam==true
        local isLiveSP=s.bInPlay and (canA or canB or hasBooster)
        if s.bInPlay and ((k~=st.AxisHQSectorIndex and k~=st.AlliedHQSectorIndex) or isLiveSP) then
            local xy=s.WorldLocation2D
            local at=vec(v3(xy.X,xy.Y,0))
            local center=at
            local rad
            -- The black circle is the sector's ASectorCaptureBooster, NOT the grid-sector centre.
            read(function()
                local list=s.CaptureBoosters
                local a=list and nitems(list,8)>0 and list[1]
                if obj(a) then
                    local p=loc(a)
                    if p then at=p end
                    local root=a.RootComponent
                    if obj(root) then
                        local r=read(function() return root:GetScaledSphereRadius() end)
                        if type(r)~="number" or r<=0 then
                            local e=read(function() return vec(root:GetScaledBoxExtent()) end)
                            if e then r=math.min(e.X,e.Y) end
                        end
                        if type(r)=="number" and r>300 and r<20000 then rad=r end
                    end
                else
                    local bl=s.CaptureBoosterWorldLocation
                    if bl and type(bl.X)=="number" and (bl.X~=0 or bl.Y~=0) and nitems(list,8)>0 then at=v3(bl.X,bl.Y,0) end
                end
            end)
            if at then
                local row={key=k,at=at,center=center,rad=rad or 3000,team=s.OwningTeam,order=s.Order or 0,
                    row=sectorRowKey(s),
                    hasBooster=hasBooster,
                    unlocked=(s.SecondsLeftTillCapProtectionOff or 0)<=0,
                    can={canA,canB},
                    power={s.AxisSectorPower,s.AlliedSectorPower},
                    progress={s.CaptureProgressAxis,s.CaptureProgressAllies}}
                if isSkirmishLike then
                    if hasBooster or canA or canB then
                        boostedOut[#boostedOut+1]=row
                    elseif row.team==0 then
                        neutralOut[#neutralOut+1]=row
                    end
                else
                    out[#out+1]=row
                end
            end
        end
    end
    if isSkirmishLike then
        if #boostedOut>0 then return boostedOut end
        if #neutralOut>0 then
            -- Pick the middle neutral tile as the active Skirmish objective during warmup before boosters flag
            return {neutralOut[math.ceil(#neutralOut/2)]}
        end
    end
    return out
end
local function getOffensiveAttackingTeam(b)
    if not b then return 0 end
    local gmType=b.state and read(function() return b.state.GameModeType end,0) or 0
    local isOff=(gmType==3) or (b.director and b.director.isOffensive) or (b.map and b.map:lower():find("_off",1,true)~=nil)
    if not isOff then return 0 end
    if ModHost and ModHost.active and ModHost.manifest then
        local mt=tonumber(ModHost.manifest.attackerTeam) or 0
        if mt==1 or mt==2 then b.offAttackingTeam=mt; return mt end
    end
    local stAtk=b.state and read(function() return b.state.OffensiveAttackingTeam end,0) or 0
    if stAtk==1 or stAtk==2 then b.offAttackingTeam=stAtk; return stAtk end
    if b.offAttackingTeam==1 or b.offAttackingTeam==2 then return b.offAttackingTeam end
    local function matchOffAtkToken(str)
        local s=tostring(str or ""):lower()
        if s=="" then return 0 end
        if s:find("offensiveger",1,true) or s:find("offensive_ger",1,true) or s:find("off_ger",1,true)
           or s:find("offensiveaxis",1,true) or s:find("offensive_axis",1,true)
           or s:find("offensivedak",1,true) or s:find("offensive_dak",1,true) then
            return 1
        end
        if s:find("offensiveus",1,true) or s:find("offensive_us",1,true) or s:find("offensiveallies",1,true)
           or s:find("offensiveuk",1,true) or s:find("offensive_uk",1,true) or s:find("offensive_gb",1,true) or s:find("offensivegb",1,true)
           or s:find("offensive_cw",1,true) or s:find("offensivecw",1,true) or s:find("offensive_8a",1,true) or s:find("offensive8a",1,true)
           or s:find("offensive_can",1,true) or s:find("offensivecan",1,true) or s:find("offensive_sov",1,true) or s:find("offensivesov",1,true)
           or s:find("offensiverus",1,true) or s:find("offensive_rus",1,true) or s:find("offensive_allies",1,true) then
            return 2
        end
        return 0
    end
    local optStr=b.gm and read(function() return tostring(b.gm.OptionsString or "") end,"") or ""
    local tokAtk=matchOffAtkToken(optStr)
    if tokAtk==0 then tokAtk=matchOffAtkToken(b.map) end
    if tokAtk==1 or tokAtk==2 then b.offAttackingTeam=tokAtk; return tokAtk end
    -- Persistent retail maps (Mortain, Elsenborn, Tobruk, Smolensk, Juno, etc.) do not encode
    -- "offensiveger"/"offensiveus" in world:GetName(). Infer authoritatively from live sector
    -- capture flags (can[1] vs can[2]) or initial all-one-team ownership and latch for the match!
    if b.rows and #b.rows>0 then
        local onlyA,onlyB,axOwned,alOwned=0,0,0,0
        for _,s in ipairs(b.rows) do
            if s.can then
                if s.can[1] and not s.can[2] then onlyA=onlyA+1
                elseif s.can[2] and not s.can[1] then onlyB=onlyB+1 end
            end
            if s.team==1 then axOwned=axOwned+1
            elseif s.team==2 then alOwned=alOwned+1 end
        end
        if onlyA>0 and onlyB==0 then b.offAttackingTeam=1; return 1 end
        if onlyB>0 and onlyA==0 then b.offAttackingTeam=2; return 2 end
        if alOwned>0 and axOwned==0 then b.offAttackingTeam=1; return 1 end
        if axOwned>0 and alOwned==0 then b.offAttackingTeam=2; return 2 end
    end
    return 0
end
local function selectGoal(b,t,p)
    local gmType=b and b.state and read(function() return b.state.GameModeType end,0) or 0
    local isSkir=(gmType==7 or gmType==8) or isSkirmishMapName(b and b.map) or (b and b.rows and #b.rows==1)
    local isOff=(not isSkir) and ((gmType==3) or (b and b.director and b.director.isOffensive) or (b and b.map and b.map:lower():find("_off",1,true)~=nil))
    local offAtk=getOffensiveAttackingTeam(b)
    local isOffDef=(offAtk==1 or offAtk==2) and (t==3-offAtk)
    local winner,best
    if not isOffDef then
        for _,s in ipairs(b.rows) do
            if s.team~=t then
                local live=s.can[t] and s.unlocked
                -- Never let s.hasBooster match an uncapturable sector in Offensive/Warfare (fixes
                -- Offensive defenders flipping into offAttack on newly unlocked _Persistent maps!).
                if live or (s.team==0 and s.unlocked and not s.can[1] and not s.can[2]) or (isSkir and s.hasBooster) then
                    local score=dist(p,s.at)+(live and 0 or 1e6)+(s.team==0 and 0 or 3e5)
                    if not best or score<best then winner=s;best=score end
                end
            end
        end
    end
    if not winner and (#b.rows==1) then
        return b.rows[1]
    end
    if not winner and isOff then
        for _,s in ipairs(b.rows) do
            if s.team==t and s.can[3-t] and s.unlocked then
                local score=dist(p,s.at)
                if not best or score<best then winner=s;best=score end
            end
        end
    end
    return winner
end
local function selectDefendGoal(b,t,refAt)
    local winner,best
    for _,s in ipairs(b.rows) do
        if s.team==t then
            local active=s.can[3-t] and s.unlocked
            local losing=((s.progress[3-t] or 0)>.02) or ((s.power[3-t] or 0)>0)
            local score=(losing and -2e6 or 0)+(active and 0 or 5e5)+(refAt and dist(refAt,s.at) or 0)
            if not best or score<best then winner=s;best=score end
        end
    end
    return winner
end
-- Lightweight spawn/GR Tactical Director synced with C++ ai_engine.cpp:
--   * Offensive mode: 100% ALL squads attack OR 100% ALL squads defend the single active Strongpoint!
--   * Warfare mode:   capture consolidation -> 1/2/3 squad probes + urgent defense recall.
--   * Skirmish mode:  all squads converge on the single active objective.
local function updateDirector(b,now)
    if not b.rows or #b.rows==0 or not b.sections then return end
    if now<(b.directorDue or 0) then return end
    b.directorDue=now+1.5
    local dir=b.director
    if not dir then
        dir={lastOwner={},isOffensive=false,teams={{phase="open",phaseAt=now,atkQuota=5},{phase="open",phaseAt=now,atkQuota=5}}}
        b.director=dir
    end
    local bases=b.state and getBases(b.state,b.map) or nil
    local atkByTeam={}
    for team=1,2 do
        local ownHQ=bases and bases[team] and bases[team][1] and bases[team][1].at
        local atk=selectGoal(b,team,ownHQ or v3(0,0,0))
        if atk and atk.team==team then atk=nil end
        atkByTeam[team]=atk
    end
    local gmType=read(function() return b.state.GameModeType end,0)
    local isSkirmish=(gmType==7 or gmType==8) or isSkirmishMapName(b.map) or (#b.rows==1)
    local isOffensive=(not isSkirmish) and ((gmType==3) or (b.map and b.map:find("_off",1,true)~=nil) or ((atkByTeam[1]~=nil)~=(atkByTeam[2]~=nil)))
    dir.isOffensive=isOffensive
    dir.isSkirmish=isSkirmish

    for _,s in ipairs(b.rows) do
        local prev=dir.lastOwner[s.key]
        if prev~=nil and prev~=s.team then
            if s.team==1 or s.team==2 then
                b.sectorFlips=(b.sectorFlips or 0)+1
                -- Compute actual A -> B strongpoint distance for Offensive distance-adaptive pacing!
                local distAB_m=450
                local nextDefSec=nil
                if isOffensive and (prev==1 or prev==2) then
                    local loseHQ=bases and bases[prev] and bases[prev][1] and bases[prev][1].at
                    nextDefSec=selectDefendGoal(b,prev,loseHQ)
                    if nextDefSec and nextDefSec.at and s.at then
                        distAB_m=dist(s.at,nextDefSec.at)/100
                    end
                end
                local alphaAB=math.max(0,math.min(1,(distAB_m-250)/500))
                local atkUnlockSec=isOffensive and math.floor(30-6*alphaAB+0.5) or 16
                local consSec=isOffensive and math.floor(44-8*alphaAB+0.5) or 25
                local fbSec=isOffensive and math.floor(22+14*alphaAB+0.5) or 20

                local win=dir.teams[s.team]
                win.phase="consolidate";win.phaseAt=now;win.capturedKey=s.key
                win.consolidateUntil=now+consSec
                win.atkGrUnlockAt=now+atkUnlockSec
                win.atkFwdWaveAt=(isOffensive and distAB_m>=460) and (now+atkUnlockSec+5) or nil
                win.atkFwdWaveUntil=(isOffensive and distAB_m>=460) and (now+atkUnlockSec+35) or nil
                win.atkBurstAt=0;win.atkBurstCount=0
                win.lastDistAB_m=distAB_m
                if b.sysProbe then
                    b.sysProbe[s.team..":"..tostring(s.key)..":def"]=nil
                    b.sysProbe[s.team..":"..tostring(s.key)..":atk_cap"]=nil
                end
                if prev==1 or prev==2 then
                    local lose=dir.teams[prev]
                    lose.phase="counter";lose.phaseAt=now
                    lose.fallbackUntil=now+fbSec;lose.fallbackSince=now
                    lose.fbBurstAt=0;lose.fbBurstCount=0
                    lose.lastDistAB_m=distAB_m
                    -- Cleanly destroy ALL old Defender/Captured System GRs (including large-army def_rear_l / def_rear_r!)
                    -- PLUS any stale rear defense GR sitting enemy-ward of the new defense sector B!
                    if b.sysGRs then
                        local loseHQ=bases and bases[prev] and bases[prev][1] and bases[prev][1].at
                        local dax,day=0,0
                        if nextDefSec and nextDefSec.at and loseHQ then
                            local vx,vy=loseHQ.X-nextDefSec.at.X,loseHQ.Y-nextDefSec.at.Y
                            local vl=math.sqrt(vx*vx+vy*vy)
                            if vl>100 then dax,day=vx/vl,vy/vl end
                        end
                        for sk,sr in pairs(b.sysGRs) do
                            if sr and sr.team==prev then
                                local isOldFlag=(sr.flag==s.key) and (sr.tag=="def" or sr.tag=="def_rear" or sr.tag=="def_rear_l" or sr.tag=="def_rear_r" or sr.tag=="atk_cap")
                                local isEnemySideOfNewB=false
                                if not isOldFlag and isOffensive and nextDefSec and nextDefSec.at and sr.at and (dax~=0 or day~=0)
                                    and (sr.tag=="def_rear" or sr.tag=="def_rear_l" or sr.tag=="def_rear_r") and sr.flag~=nextDefSec.key then
                                    local pr=(sr.at.X-nextDefSec.at.X)*dax+(sr.at.Y-nextDefSec.at.Y)*day
                                    if pr<-2000 then isEnemySideOfNewB=true end
                                end
                                if isOldFlag or isEnemySideOfNewB then
                                    if liveObj(b,sr.actor) and id(sr.actor)==sr.key then
                                        read(function() sr.actor:K2_DestroyActor() end)
                                    end
                                    b.sysGRs[sk]=nil
                                    if b.sysProbe then b.sysProbe[sk]=nil end
                                    botFixLog(("SystemGR [%s] cleaned on sector flip team=%d flag=%s"):format(tostring(sr.tag),prev,tostring(sr.flag)))
                                end
                            end
                        end
                    end
                    -- Immediately clear stale OPs belonging to losing team on the lost sector & reset team OP cooldowns
                    if b.posts then
                        for pk,pr in pairs(b.posts) do
                            if pr and not pr.manual and pr.op and pr.team==prev and pr.flag==s.key then
                                if liveObj(b,pr.actor) and id(pr.actor)==pr.key then
                                    read(function() pr.actor:K2_DestroyActor() end)
                                end
                                b.posts[pk]=nil
                                if b.cooldowns then b.cooldowns[pk]=0 end
                            end
                        end
                    end
                    if b.cooldowns then
                        local pfx=tostring(prev)..":"
                        for ck in pairs(b.cooldowns) do
                            if type(ck)=="string" and ck:sub(1,#pfx)==pfx then
                                b.cooldowns[ck]=0
                            end
                        end
                    end
                end
                b.postAt=0
                note(("Director capture sector=%s owner=%d->%d distAB=%.0fm (consolidate=%ds atkGrUnlock=%ds fallback=%ds)"):format(
                    tostring(s.key),prev,s.team,distAB_m,consSec,atkUnlockSec,fbSec))
            end
        end
        dir.lastOwner[s.key]=s.team
    end

    local summary={}
    for team=1,2 do
        local td=dir.teams[team]
        local ownHQ=bases and bases[team] and bases[team][1] and bases[team][1].at
        local oppHQ=bases and bases[3-team] and bases[3-team][1] and bases[3-team][1].at
        local ax,ay,cx,cy=1,0,0,1
        if ownHQ and oppHQ then
            local dx,dy=ownHQ.X-oppHQ.X,ownHQ.Y-oppHQ.Y
            if math.abs(dx)>=math.abs(dy) then ax,ay=(dx>=0 and 1 or -1),0
            else ax,ay=0,(dy>=0 and 1 or -1) end
            cx,cy=-ay,ax
        end
        local atk=atkByTeam[team]
        local def=selectDefendGoal(b,team,atk and atk.at or oppHQ)
        td.atk=atk;td.def=def;td.ax=ax;td.ay=ay;td.cx=cx;td.cy=cy
        local units={}
        for u,sec in pairs(b.sections[team]) do
            if sec.members[1] and sec.members[1].enabled then units[#units+1]=u end
        end
        table.sort(units)
        local nSq=#units
        local atkQuota=0
        local reason="hold"
        if isOffensive then
            -- OFFENSIVE MODE: 100% ALL-IN attack OR 100% ALL-IN defend the single active Strongpoint!
            if atk then atkQuota=nSq;reason="offAttack"
            else atkQuota=0;reason="offDefend" end
        elseif isSkirmish or not def or (atk and atk.team==0) then
            atkQuota=atk and nSq or 0;reason="openMid"
        elseif not atk then
            atkQuota=0;reason="defOnly"
        else
            -- Proportional Warfare quota synced 1:1 with C++ ai_engine.cpp!
            local eCap=def.progress[3-team] or 0
            local ePow=def.power[3-team] or 0
            local oPow=def.power[team] or 0
            local losing=(eCap>.02) or (ePow>0 and ePow>=oPow)
            local critical=(eCap>.24) or (ePow>=oPow+3)
            local minDefKeep=(nSq>=4) and 2 or 1
            local maxAtkCap=math.max(1,nSq-minDefKeep)
            local function pctQuota(pct)
                return math.max(1,math.min(maxAtkCap,math.floor((nSq*pct+50)/100)))
            end
            if critical then
                atkQuota=math.max(1,math.min(math.max(1,nSq-2),math.floor((nSq*18+50)/100)));reason="criticalDef"
            elseif losing then
                atkQuota=math.max(1,math.min(math.max(1,nSq-2),math.floor((nSq*35+50)/100)));reason="losingDef"
            elseif td.phase=="consolidate" then
                local el=now-(td.phaseAt or now)
                if el<18 then atkQuota=pctQuota(20);reason="probe1"
                elseif el<38 then atkQuota=pctQuota(40);reason="probe2"
                else td.phase="push";atkQuota=pctQuota(55);reason="probe3" end
            elseif td.phase=="counter" then
                local el=now-(td.phaseAt or now)
                if el<25 then atkQuota=pctQuota(65);reason="counter"
                else td.phase="push";atkQuota=pctQuota(55);reason="push" end
            else
                atkQuota=pctQuota(55);reason="push"
            end
        end
        td.atkQuota=atkQuota;td.reason=reason
        local function isLiveSysSlot(flagKey,tag)
            if not b.sysGRs or not flagKey then return false end
            local r=b.sysGRs[team..":"..tostring(flagKey)..":"..tag]
            return r and not r.dismantled and liveObj(b,r.actor) and id(r.actor)==r.key
        end
        local liveFlankTags={}
        local liveBaseAtkTags={}
        if atk then
            if isLiveSysSlot(atk.key,"atk_flank_l") then liveFlankTags[#liveFlankTags+1]="atk_flank_l" end
            if isLiveSysSlot(atk.key,"atk_flank_r") then liveFlankTags[#liveFlankTags+1]="atk_flank_r" end
            if isLiveSysSlot(atk.key,"atk_flank")   then liveFlankTags[#liveFlankTags+1]="atk_flank"   end
            if isLiveSysSlot(atk.key,"atk1") then liveBaseAtkTags[#liveBaseAtkTags+1]="atk1" end
            if isLiveSysSlot(atk.key,"atk2") then liveBaseAtkTags[#liveBaseAtkTags+1]="atk2" end
            if isLiveSysSlot(atk.key,"atk3") then liveBaseAtkTags[#liveBaseAtkTags+1]="atk3" end
        end
        if #liveBaseAtkTags==0 then liveBaseAtkTags={"atk1","atk2"} end
        local liveRearDefTags={}
        if def then
            if isLiveSysSlot(def.key,"def_rear_l") then liveRearDefTags[#liveRearDefTags+1]="def_rear_l" end
            if isLiveSysSlot(def.key,"def_rear_r") then liveRearDefTags[#liveRearDefTags+1]="def_rear_r" end
            if isLiveSysSlot(def.key,"def_rear")   then liveRearDefTags[#liveRearDefTags+1]="def_rear"   end
        end
        -- Route 35-45% of attackers onto active Red-Zone/Flank GRs (BOTH Offensive & Warfare!) so attackers
        -- pour in from infiltrated flanks instead of all spawning on blue-zone frontal GRs!
        local flankQuota=0
        if #liveFlankTags>0 and atkQuota>=2 then
            local pct=(#liveFlankTags>=2) and 48 or 38
            flankQuota=math.max(1,math.min(atkQuota-1,math.floor((atkQuota*pct+50)/100)))
        end
        local atkIdx,defIdx,flankIdx,rearDefIdx=0,0,0,0
        for i,u in ipairs(units) do
            local sec=b.sections[team][u]
            local isAtk=(atk~=nil) and (i<=atkQuota)
            local role=isAtk and "attack" or "defend"
            local goal=isAtk and atk or (def or atk)
            local grSlot
            if isAtk then
                atkIdx=atkIdx+1
                if flankQuota>0 and atkIdx>(atkQuota-flankQuota) then
                    flankIdx=flankIdx+1
                    grSlot=liveFlankTags[1+((flankIdx-1)%#liveFlankTags)]
                else
                    grSlot=liveBaseAtkTags[1+((atkIdx-1)%#liveBaseAtkTags)]
                end
            else
                defIdx=defIdx+1
                -- Route ~65% of defenders onto rear/flank defense GRs (def_rear / def_rear_l / def_rear_r)
                -- in BOTH Offensive & Warfare, leaving ~35% on black-circle def GR (breaks black-circle spawn clumping!)
                if #liveRearDefTags>0 and defIdx>=2 and (defIdx%3~=1) then
                    rearDefIdx=rearDefIdx+1
                    grSlot=liveRearDefTags[1+((rearDefIdx-1)%#liveRearDefTags)]
                else
                    grSlot="def"
                end
            end
            sec.order={role=role,goal=goal,grSlot=grSlot,reason=reason}
        end
        local flankTag=flankQuota>0 and (",flank="..flankQuota.."/"..#liveFlankTags) or ""
        summary[team]=("T%d=%s(atk=%d/%d,a=%s,d=%s%s)"):format(team,reason,atkQuota,nSq,
            atk and tostring(atk.key) or "-",def and tostring(def.key) or "-",flankTag)
    end
    local tag=(isOffensive and "[OFF] " or "[WAR] ")..table.concat(summary," ")
    if tag~=dir.lastLog then
        dir.lastLog=tag
        note("Director "..tag)
    end
end
local function updateWorld(b,st,now)
    if (b.worldDue or 0)>now then return end
    b.worldDue=now+.45
    b.rows=captureRows(st)
    if #b.rows==0 then
        once(b,"noSector","no active non-HQ flag; waiting for sectors")
    else
        local a={}
        for _,s in ipairs(b.rows) do
            a[#a+1]=("%s:%s@%.0f,%.0f r%.0f(%s%s)"):format(s.key,s.team,s.at.X,s.at.Y,s.rad or 0,s.can[1] and "A" or "-",s.can[2] and "B" or "-")
        end
        local state=table.concat(a," ")
        if state~=b.flags then
            note("front "..state:sub(1,400))
            b.flags=state
            b.directorDue=0
        end
        updateDirector(b,now)
    end
end
local function spaceForInfantry(b,h,spot)
    if not obj(b.sys) then return false end
    local top=step(spot,0,0,6)
    local blocked=b.sys:CapsuleTraceSingle(h.actor,spot,top,45,91,0,false,{},0,{},true,clearColor,clearColor,0)
    b.queries=b.queries+1
    if blocked then
        b.blockedBirths=(b.blockedBirths or 0)+1
        if b.blockedBirths==1 or b.blockedBirths%50==0 then
            note("occupied spawn candidates skipped="..b.blockedBirths)
        end
    end
    return blocked==false
end
local stepOffDirsStrict={0,.65,-.65,1.25,-1.25}
local stepOffDirsRelaxed={0,.65,-.65,1.25,-1.25,2.2,-2.2,math.pi}
local function stepOffHQ(b,h,spot,yaw,relaxed,traceLimit)
    if b.noHeight then return yaw end
    local maxDz=relaxed and 85 or 58
    local dirs=relaxed and stepOffDirsRelaxed or stepOffDirsStrict
    local tried=0
    local maxDirs=relaxed and 3 or 2
    for _,delta in ipairs(dirs) do
        if traceLimit and b.queries>=traceLimit then break end
        if tried>=maxDirs then break end
        tried=tried+1
        local dir=yaw+delta
        local vx,vy=210*math.cos(dir),210*math.sin(dir)
        local q=ground(b,h.actor,step(spot,vx,vy),85,288)
        if q and math.abs(spot.Z-q.Z)<maxDz and (not traceLimit or b.queries<traceLimit)
            and not trace(b,h.actor,step(spot,0,0,6),step(q,0,0,6),true) then
            return dir
        end
    end
    return false
end
local function _cmpRank(a,c) return a.w<c.w end
local function _spotClearOfUnits(b,bot,landing,here)
    if here and dist(landing,here)<=320 then return false end
    for _,other in ipairs(b.slots) do
        if other~=bot and other.alive then
            local pos=other.pos or loc(other.pawn)
            if pos and dist(landing,pos)<310 then return false end
        end
    end
    return true
end
local Posts,squadGoal
local function deployment(b,st,bot,here,now)
    local bases=getBases(st,b.map)
    local pool={}
    local seen={}
    once(b,"hqSeen","open HQ axis="..#bases[1].." allies="..#bases[2])
    local myPlatoon=read(function()return bot.ps:GetPlatoon()end)
    local myOpKey=b.posts and b.posts[bot.team..":"..bot.unit] and b.posts[bot.team..":"..bot.unit].key
    local sp=st.RegisteredSpawns
    for i=1,nitems(sp,1024) do
        local a=sp[i]
        if liveObj(b,a) and a.m_OwningTeam==bot.team and not a:IsSpawningBlocked() then
            local k=id(a)
            if k and not seen[k] and not isPreplacedHQ(b.map,a) and not kind(a,"/Script/HLL.BaseLineSectorSpawn") then
                local isGr=kind(a,"/Script/HLL.Garrison")
                local isOp=not isGr and kind(a,"/Script/HLL.Outpost")
                local isAir=not isGr and not isOp and isDynamicSpawn(a)
                local allow=isGr or isAir
                if isOp then
                    local opPlat=read(function()return a.m_OwningPlatoon or a.m_owningPlatoon end)
                    allow=(k==myOpKey) or (obj(myPlatoon) and obj(opPlat) and same(opPlat,myPlatoon))
                end
                if allow then
                    local at=loc(a)
                    if at then
                        local hotRad=2200
                        if isGr and b.sysGRs then
                            local tdHot=b.director and b.director.teams and b.director.teams[bot.team]
                            local inFreshFallback=tdHot and tdHot.fallbackSince and (now-(tdHot.fallbackSince or 0))<16
                            for sk,sr in pairs(b.sysGRs) do
                                if sr and sr.key==k and sr.tag=="def" then
                                    local hasRear=false
                                    for _,rtag in ipairs({":def_rear",":def_rear_l",":def_rear_r"}) do
                                        local rear=b.sysGRs[bot.team..":"..tostring(sr.flag)..rtag]
                                        if rear and not rear.dismantled and liveObj(b,rear.actor) and id(rear.actor)==rear.key then
                                            hasRear=true;break
                                        end
                                    end
                                    if inFreshFallback then
                                        hotRad=1800
                                    elseif hasRear then
                                        hotRad=2800
                                    end
                                    break
                                end
                            end
                        end
                        local hot=false
                        if b.humanSide==3-bot.team and b.here and dist(at,b.here)<hotRad then hot=true end
                        if not hot then
                            for _,q in ipairs(b.slots) do
                                if q.alive and q.team~=bot.team and q.pos and dist(at,q.pos)<hotRad then hot=true;break end
                            end
                        end
                        if not hot then
                            seen[k]=true
                            pool[#pool+1]={key=k,actor=a,at=at,post=true,gr=isGr,op=isOp}
                        end
                    end
                end
            end
        end
    end
    for _,h in ipairs(bases[bot.team]) do
        if not seen[h.key] then
            seen[h.key]=true
            pool[#pool+1]=h
        end
    end
    -- Inject Remagen Permanent Railway Bridgehead GRs (bypassing HLL's 100m Red-Zone IsSpawningBlocked
    -- lock so bots keep pouring onto both ends of Ludendorff Bridge railway even after the sector flips!)
    if b.sysGRs then
        for _,sr in pairs(b.sysGRs) do
            if sr and sr.remagenPermRail and sr.team==bot.team and liveObj(b,sr.actor) and id(sr.actor)==sr.key then
                local rk=sr.key
                local already=false
                for _,eh in ipairs(pool) do
                    if eh.key==rk then eh.permRail=true; already=true; break end
                end
                if not already then
                    local rat=loc(sr.actor) or sr.at
                    if rat then
                        local hot12=false
                        if b.humanSide==3-bot.team and b.here and dist(rat,b.here)<1200 then hot12=true end
                        if not hot12 then
                            for _,q in ipairs(b.slots) do
                                if q.alive and q.team~=bot.team and q.pos and dist(rat,q.pos)<1200 then hot12=true; break end
                            end
                        end
                        if not hot12 then
                            seen[rk]=true
                            pool[#pool+1]={key=rk,actor=sr.actor,at=rat,post=true,gr=true,op=false,permRail=true}
                        end
                    end
                end
            end
        end
    end
    if #pool==0 then return end
    b.clogged=b.clogged or {}
    b.spawnCache=b.spawnCache or {}
    local refPos=(bases[bot.team][1] and bases[bot.team][1].at) or here or pool[1].at
    local activeGoal,section=squadGoal(b,bot,refPos)
    activeGoal=activeGoal or selectGoal(b,bot.team,refPos)
    local order=section and section.order
    local prefSysKey,prefRearKey
    if order and order.goal and order.grSlot and b.sysGRs then
        local keyPrefix=bot.team..":"..tostring(order.goal.key)..":"
        local sr=b.sysGRs[keyPrefix..order.grSlot]
        if sr and not sr.dismantled and obj(sr.actor) and id(sr.actor)==sr.key then
            prefSysKey=sr.key
        end
        if order.grSlot=="def" or order.grSlot=="def_rear" or order.grSlot=="def_rear_l" or order.grSlot=="def_rear_r" then
            local altTags=(order.grSlot=="def") and {"def_rear_l","def_rear_r","def_rear"} or {"def","def_rear_r","def_rear_l","def_rear"}
            for _,atag in ipairs(altTags) do
                if atag~=order.grSlot then
                    local rr=b.sysGRs[keyPrefix..atag]
                    if rr and not rr.dismantled and obj(rr.actor) and id(rr.actor)==rr.key then
                        prefRearKey=rr.key
                        break
                    end
                end
            end
        end
    end
    b.spawnLoad=b.spawnLoad or {}
    local function getSpawnCongestionPenalty(spKey)
        local rec=b.spawnLoad[spKey]
        if not rec then return 0 end
        local dt=now-(rec.t or now)
        if dt>=10.0 or dt<0 then b.spawnLoad[spKey]=nil; return 0 end
        local decayed=rec.cnt*(1.0-dt/10.0)
        return decayed*3500 -- +35m weight per recent bot within 10s -> natural load balancing across GRs!
    end
    local function recordSpawnLoad(spKey)
        local rec=b.spawnLoad[spKey]
        local cur=0
        if rec then
            local dt=now-(rec.t or now)
            if dt>=0 and dt<10.0 then cur=rec.cnt*(1.0-dt/10.0) end
        end
        b.spawnLoad[spKey]={cnt=cur+1.0,t=now}
    end
    local myOpRow=b.posts and b.posts[bot.team..":"..bot.unit]
    local defMidRow=b.sysGRs and b.sysGRs[bot.team..":mid:def_mid"]
    local defMidKey=(defMidRow and not defMidRow.dismantled and liveObj(b,defMidRow.actor) and id(defMidRow.actor)==defMidRow.key) and defMidRow.key or nil
    local teamCurDef=b.director and b.director.teams and b.director.teams[bot.team] and b.director.teams[bot.team].def
    local ranked={}
    for _,h in ipairs(pool) do
        local goal=activeGoal or selectGoal(b,bot.team,h.at)
        local cmp=(goal and goal.at) or (bot.team==b.side and here) or h.at
        local dCmp=dist(h.at,cmp)
        local weight=dCmp
        if prefSysKey and h.key==prefSysKey then
            local isFlankSlot=(order.grSlot=="atk_flank" or order.grSlot=="atk_flank_l" or order.grSlot=="atk_flank_r")
            local isDefSlot=(order.grSlot=="def" or order.grSlot=="def_rear" or order.grSlot=="def_rear_l" or order.grSlot=="def_rear_r")
            local bonus=isFlankSlot and 26000 or (isDefSlot and 22000 or 11000)
            weight=weight-bonus
        elseif prefRearKey and h.key==prefRearKey then
            weight=weight-14000
        end
        if h.op then
            local opSectorOk=(dCmp<28000)
            if opSectorOk and myOpRow and myOpRow.key==h.key and goal and myOpRow.flag and myOpRow.flag~=goal.key then
                opSectorOk=false
            end
            if opSectorOk then weight=weight-30000 end
        end
        if defMidKey and h.key==defMidKey then
            local refDef=teamCurDef or goal
            if refDef and refDef.at and dist(h.at,refDef.at)>15000 then
                weight=weight+20000
            end
        end
        if h.permRail then
            -- Strongly prioritize Permanent Remagen Railway Bridgehead GRs when fighting over Ludendorff Bridge
            -- or crossing the Rhine to the far bank!
            local ownHqRef=bases[bot.team] and bases[bot.team][1] and bases[bot.team][1].at
            local isBridgeOrFarBank=(goal and ((goal.order or -1)==2 or (ownHqRef and goal.at and (goal.at.Y*ownHqRef.Y)<0)))
            if isBridgeOrFarBank then
                weight=weight-36000
            end
        end
        weight=weight+getSpawnCongestionPenalty(h.key)
        if (b.recent[h.key] or -1)>now then weight=weight+1400 end
        if (b.clogged[h.key] or -1)>now then weight=weight+1e6 end
        ranked[#ranked+1]={h=h,w=weight}
    end
    table.sort(ranked,_cmpRank)
    bot.placement=(bot.placement or 0)+1
    local traceLimit=b.queries+((b.births==0) and 24 or 16) -- Generous trace budget so Skirmish/HQ probes never starve before pass 2!
    local maxTries=math.min(3,#ranked)
    local tried=0
    for idx=1,#ranked do
        if b.queries>=traceLimit then break end
        local which=ranked[idx].h
        if tried>0 and (b.clogged[which.key] or -1)>now then break end
        tried=tried+1
        local post=which.post==true
        local dest=activeGoal or selectGoal(b,bot.team,which.at)
        local yaw=dest and bearing(which.at,dest.at) or 0
        if not post and bot.team==b.side and here and not b.checkedAnchor then
            b.checkedAnchor=true
            local distance=dist(here,which.at)
            note(("deployment sample player=%.0f,%.0f,%.0f hq=%s distance=%.2fm dz=%.2fm"):format(
                here.X,here.Y,here.Z,short(which.actor),distance/100,(here.Z-which.at.Z)/100))
            local own=true
            for _,other in ipairs(bases[3-b.side]) do if dist(here,other.at)<distance then own=false end end
            if own and distance<15500 and math.abs(here.Z-which.at.Z)<20000 then
                local f=read(function() return vec(b.hero:GetActorForwardVector()) end)
                b.playerBase={key=which.key,pos=here,yaw=f and math.atan(f.Y,f.X) or yaw}
                b.sampleZ=here.Z
            end
        end
        local sample=not post and b.playerBase and b.playerBase.key==which.key and bot.team==b.side and b.playerBase.pos
        local cache=b.spawnCache[which.key]
        if cache and (now>cache.exp or dist(cache.at,which.at)>60) then
            b.spawnCache[which.key]=nil
            cache=nil
        end
        -- Fast path: reuse a recently verified ground spot in the spawn ring (<= 1 capsule trace!)
        local spBlocked=(not which.permRail) and which.actor:IsSpawningBlocked()
        if cache and #cache.spots>0 and not spBlocked and which.actor.m_OwningTeam==bot.team then
            local nC=#cache.spots
            local startC=((bot.num+bot.life+bot.placement)%nC)
            local checkedCached=0
            for ci=0,nC-1 do
                if b.queries>=traceLimit or checkedCached>=3 then break end
                local entry=cache.spots[1+((startC+ci)%nC)]
                if entry and entry.pos and not isPointUnderwater(b,which.actor,step(entry.pos,0,0,-99),0,true)
                    and _spotClearOfUnits(b,bot,entry.pos,here) then
                    checkedCached=checkedCached+1
                    if spaceForInfantry(b,which,entry.pos) then
                        b.recent[which.key]=now+1.4;b.clogged[which.key]=nil
                        recordSpawnLoad(which.key)
                        return {pose=trans(entry.pos,entry.exit or yaw),pos=entry.pos,hq=which,near=entry.near==true}
                    end
                end
            end
        end
        local failGround,failClear,failSpace,failExit=0,0,0,0
        for pass=1,2 do
            if b.queries>=traceLimit then break end
            local relaxedPost=post and pass==2
            for i=1,4 do
                if b.queries>=traceLimit then break end
                local a=yaw+2.399963*(i+bot.num+bot.life+bot.faults)+bot.placement*.61
                local radius
                if relaxedPost then
                    radius=340+120*i
                else
                    -- Wide 5.5m..13.5m spawn dispersion ring around GR/OPs (breaks immediate post-spawn clumping!)
                    radius=(post and 550 or 380)+180*i+(bot.num%4)*45
                end
                if sample then
                    a=b.playerBase.yaw+((bot.num%5)-2)*.19+((i-1)*1.9)+bot.faults*.93+math.floor(bot.num/12)*.8+(bot.placement-1)*.7
                    radius=420+(bot.num%4)*120+45*i
                end
                local p
                if which.permRail then
                    -- Tight corridor along the Ludendorff Bridge railway tracks (NEVER throw bots 12m sideways off the bridge!)
                    local latOff=(((i+bot.num+bot.placement)%3)-1)*145
                    local alongDir=((i+bot.life)%2==0) and 1 or -1
                    local alongOff=(165+i*105+(bot.num%3)*40)*alongDir
                    p=step(which.at,latOff,alongOff)
                else
                    p=step(sample or which.at,radius*math.cos(a),radius*math.sin(a))
                end
                local landing,landActor,landComp
                if post then
                    if relaxedPost then
                        landing,landActor,landComp=ground(b,which.actor,step(p,0,0,99),140,340)
                        if landing and math.abs(landing.Z-which.at.Z-99)>190 then landing=nil end
                    else
                        landing,landActor,landComp=ground(b,which.actor,step(p,0,0,99),95,300)
                        if landing and math.abs(landing.Z-which.at.Z-99)>105 then landing=nil end
                    end
                else
                    if sample then
                        landing,landActor,landComp=ground(b,which.actor,p,95,355)
                        if not landing then landing=step(p,0,0,12) end
                    else
                        landing,landActor,landComp=landingAt(b,which,p)
                        if not landing and pass==2 then
                            landing,landActor,landComp=ground(b,which.actor,step(p,0,0,350),450,1200)
                        end
                    end
                end
                if landing and isPointUnderwater(b,which.actor,step(landing,0,0,-99)) then
                    landing=nil
                elseif landing and landActor and not isLandscapeSurface(landActor,landComp) then
                    local badSurf,badWhy=isBadOrRoofSurface(b,which.actor,step(landing,0,0,-99),landActor,landComp,true,which.permRail==true)
                    -- On HQ / PreplacedSpawn anchors, allow flat concrete/compound/spawn floors (only block water & elevated roofs!);
                    -- On Remagen Permanent Railway Bridgehead GRs, allowBridge=true permits spawning directly on the elevated railway deck!
                    if badSurf and (post or badWhy=="water" or badWhy=="roof_void") then landing=nil end
                end
                if not landing then
                    failGround=failGround+1
                elseif not _spotClearOfUnits(b,bot,landing,here) then
                    failClear=failClear+1
                elseif b.queries>=traceLimit then
                    break
                elseif not spaceForInfantry(b,which,landing) then
                    failSpace=failSpace+1
                else
                    local exit=stepOffHQ(b,which,landing,yaw,relaxedPost or which.permRail==true,traceLimit)
                    if not exit then
                        if b.queries>=traceLimit then break end
                        failExit=failExit+1
                    elseif (which.permRail or not which.actor:IsSpawningBlocked()) and which.actor.m_OwningTeam==bot.team then
                        if not cache then
                            cache={at=which.at,exp=now+10.0,spots={}}
                            b.spawnCache[which.key]=cache
                        else
                            cache.exp=now+10.0
                        end
                        if #cache.spots<24 then
                            cache.spots[#cache.spots+1]={pos=landing,exit=exit,near=(sample~=nil and sample~=false)}
                        else
                            cache.spots[1+((bot.num+bot.placement)%24)]={pos=landing,exit=exit,near=(sample~=nil and sample~=false)}
                        end
                        b.recent[which.key]=now+1.4;b.clogged[which.key]=nil
                        recordSpawnLoad(which.key)
                        return {pose=trans(landing,exit),pos=landing,hq=which,near=sample~=nil and sample~=false}
                    end
                end
            end
        end
        if b.queries<traceLimit and (post or #pool>1) then b.clogged[which.key]=now+5.5 end
        b.clogLog=b.clogLog or {}
        if now>=(b.clogLog[which.key] or 0) then
            b.clogLog[which.key]=now+12
            note(("spawn clogged %s (%s) bot=%s ground=%d clear=%d space=%d exit=%d q=%d/%d at=%.0f,%.0f,%.0f"):format(
                short(which.actor),post and (which.gr and "GR" or (which.op and "OP" or "POST")) or "HQ",
                bot.tag,failGround,failClear,failSpace,failExit,b.queries,traceLimit,which.at.X,which.at.Y,which.at.Z))
        end
        if tried>=maxTries then break end
    end
end
function squadGoal(b,bot,p)
    local section=b.sections and b.sections[bot.team][bot.unit]
    if not section then return selectGoal(b,bot.team,p) end
    local lead
    for _,member in ipairs(section.members) do
        if member.alive and member.pos and member.leader then lead=member;break end
    end
    if not lead then
        for _,member in ipairs(section.members) do
            if member.alive and member.pos then lead=member;break end
        end
    end
    if not lead then
        local directed=section.order and section.order.goal
        return directed or selectGoal(b,bot.team,p),section
    end
    section.lead=lead
    local directed=section.order and section.order.goal
    if directed then
        section.guide=lead.num;section.front=b.rows;section.goal=directed
    elseif section.front~=b.rows or section.guide~=lead.num then
        section.guide=lead.num;section.front=b.rows;section.goal=selectGoal(b,bot.team,lead.pos)
    end
    return section.goal,section,lead
end

local function ownsLife(b,bot,p)
    if not bot.alive or not myBody(bot) or not same(bot.pawn,p) or not obj(b.pc)
        or not obj(bot.ps) or not bot.ps.bIsABot or not same(p.PlayerState,bot.ps)
        or not same(bot.ai.PlayerState,bot.ps) or not same(p:GetController(),bot.ai)
        or id(bot.ps)==b.human or b.roster[id(bot.ps)]~=bot
        or same(p,b.pc.AcknowledgedPawn) or same(p,b.pc:K2_GetPawn())
        or same(p,b.hero) or same(bot.ps,b.pc.PlayerState) then return false end
    return true
end
local function usableActor(b,p)
    return liveObj(b,p)
end
-- With HLLBotFix C++ VTable hooks active (AShooterBot::Destroyed, AShooterAIController::BeginInactiveState,
-- AShooterGameMode::FinishRestartPlayer), bots safely use UE4's native damage, hitboxes, headshot/melee
-- audio, blood VFX, ragdoll physics, and 5-second corpse cleanup without detaching the local player.
local function openLife(b,bot)
    bot.lifeHUD=nil;bot.hurtPending=nil;bot.lastHurtAt=nil
    local p=bot.pawn
    if not ownsLife(b,bot,p) or p:GetHealthState()~=2 then return end
    local cap=p:GetCurrentHealth()
    if type(cap)~="number" or cap<1 or cap>500 then return end
    if type(p.bCanBeDamaged)=="boolean" and not p.bCanBeDamaged then p.bCanBeDamaged=true end
    -- MaxCriticalChances = -1 skips the 300s downed/bleedout state so lethal hits go straight to Die() -> ragdoll.
    read(function() p.MaxCriticalChances=-1 end)
    bot.lifeHUD={key=bot.body,owner=bot.owner,number=bot.life,hp=cap,last=cap}
    if bot.num<=2 and bot.life==1 then
        note(("%s native life cap=%.0f fixActive=%s"):format(bot.tag,cap,tostring(b.nativeFix==true)))
    end
end
local function _getLastDamageCauser(p) return p.LastDamageCauser end
local function checkHealth(b,bot,now,hs,current)
    local life=bot.lifeHUD
    local p=bot.pawn
    if not life or bot.body~=life.key or bot.life~=life.number or bot.owner~=life.owner then return false end
    if not usableActor(b,p) or not myBody(bot) then return true end
    if hs==nil then hs=p:GetHealthState() end
    if hs~=2 then return true end
    if current==nil then current=p:GetCurrentHealth() end
    if type(current)~="number" or current<=0 then return true end
    if current<life.last then
        if not life.hurt or now-(life.hurt.at or 0)>.12 then
            local okC,causer=pcall(_getLastDamageCauser,p)
            causer=okC and causer or nil
            local from=(obj(causer) and loc(causer)) or (b.here and bot.pos and dist(b.here,bot.pos)<cfg.range and b.here) or nil
            life.hurt={from=from,actor=obj(causer) and causer or b.hero,at=now}
        end
        bot.lastHurtAt=now
    end
    life.last=current
    return false
end

-- Generated local identifiers (ordinary character items only).
local function ordinaryIndex()
    return {
        Uniform={
            {"GerAT01",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_AT_SK","Heer_Summer",false},
            {"GerAT02",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_AT","Heer_Winter",true},
            {"GerAT03",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_AT","Smock_Summer",true},
            {"GerAT04",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_AT","Smock_Winter",true},
            {"GerAT05",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_AT","Fallshirmjager",true},
            {"GerAss01",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_AS_SK","Heer_Summer",false},
            {"GerAss02",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_AS","Heer_Winter",true},
            {"GerAss03",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_AS","Smock_Summer",true},
            {"GerAss04",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_AS","Smock_Winter",true},
            {"GerAss05",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_AS","Fallshirmjager",true},
            {"GerCom01",17,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Commander/GER_Commander","Commander",false},
            {"GerCre01",17,120832,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Tankers/GER_tanker_01","Tankers",false},
            {"GerCre02",1,100352,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Tankers/GER_tanker_02","Tankers",true},
            {"GerCre03",1,100352,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Tankers/GER_tanker_03","Tankers",true},
            {"GerTc02",1,20480,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Tankers/GER_tanker_02","Tankers",true},
            {"GerTc03",1,20480,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Tankers/GER_tanker_03","Tankers",true},
            {"GerEng01",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_EN_SK","Heer_Summer",false},
            {"GerEng02",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_EN","Heer_Winter",true},
            {"GerEng03",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_EN","Smock_Summer",true},
            {"GerEng04",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_EN","Smock_Winter",true},
            {"GerEng05",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_EN","Fallshirmjager",true},
            {"GerMed01",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_ME_SK","Heer_Summer",false},
            {"GerMed02",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_ME","Heer_Winter",true},
            {"GerMed03",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_ME","Smock_Summer",true},
            {"GerMed04",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_ME","Smock_Winter",true},
            {"GerMed05",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_ME","Fallshirmjager",true},
            {"GerMG01",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_MG_SK","Heer_Summer",false},
            {"GerMG02",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_MG","Heer_Winter",true},
            {"GerMG03",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_MG","Smock_Summer",true},
            {"GerMG04",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_MG","Smock_Winter",true},
            {"GerMG05",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_MG","Fallshirmjager",true},
            {"GerOff01",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_OF_SK","Heer_Summer",false},
            {"GerOff02",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_OF","Heer_Winter",true},
            {"GerOff03",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_OF","Smock_Summer",true},
            {"GerOff04",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_OF","Smock_Winter",true},
            {"GerOff05",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_OF","Fallshirmjager",true},
            {"GerRif01",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_RF_SK","Heer_Summer",false},
            {"GerRif02",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_RF","Heer_Winter",true},
            {"GerRif03",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_RF","Smock_Summer",true},
            {"GerRif04",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_RF","Smock_Winter",true},
            {"GerRif05",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_RF","Fallshirmjager",true},
            {"GerSup01",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_SPA_SK","Heer_Summer",false},
            {"GerSup02",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_SPA","Heer_Winter",true},
            {"GerSup03",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_SPA","Smock_Summer",true},
            {"GerSup04",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_SPA","Smock_Winter",true},
            {"GerSup05",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_SPA","Fallshirmjager",true},
            {"GerRad01",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Summer/TPP_GER_Heer_Summer_SPR_SK","Heer_Summer",false},
            {"GerRad02",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Heer_Winter/GER_Heer_Winter_SPR","Heer_Winter",true},
            {"GerRad03",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Summer/GER_Summer_smock_SPR","Smock_Summer",true},
            {"GerRad04",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Winter/GER_Winter_smock_SPR","Smock_Winter",true},
            {"GerRad05",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Fallshirmjager/GER_Fallshirmjager_SPR","Fallshirmjager",true},
            {"USAT01",2,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_AntiTank","1941",false},
            {"USAT02",2,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_AT","Winter",true},
            {"USAT03",2,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_AT","Assault_Vest",true},
            {"USAT05",2,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_AT","Airborne",true},
            {"USAss01",2,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_Assault","1941",false},
            {"USAss02",2,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_AS","Winter",true},
            {"USAss03",2,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_AS","Assault_Vest",true},
            {"USAss05",2,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_AS","Airborne",true},
            {"USCom01",2,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Commander/US_Commander","Commander",false},
            {"USCre01",2,120832,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Tanker/US_tanker_01","Tanker",false},
            {"USCre02",2,100352,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Tanker/US_tanker_02","Tanker",true},
            {"USCre03",2,120832,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Tanker/US_Tank_Mech","Tanker",true},
            {"USTc02",2,20480,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Tanker/US_tanker_02","Tanker",true},
            {"USEng01",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_EN","1941",false},
            {"USEng02",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_EN","Winter",true},
            {"USEng03",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_EN","Assault_Vest",true},
            {"USEng05",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_EN","Airborne",true},
            {"USMed01",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_Medic","1941",false},
            {"USMed02",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_ME","Winter",true},
            {"USMed03",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_ME","Assault_Vest",true},
            {"USMed05",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_ME","Airborne",true},
            {"USMG01",2,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_MG","1941",false},
            {"USMG02",2,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_MG","Winter",true},
            {"USMG03",2,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_MG","Assault_Vest",true},
            {"USMG05",2,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_MG","Airborne",true},
            {"USOff01",2,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_Officer","1941",false},
            {"USOff02",2,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_OF","Winter",true},
            {"USOff03",2,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_OF","Assault_Vest",true},
            {"USOff05",2,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_OF","Airborne",true},
            {"USRif01",2,98309,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_Rifleman","1941",false},
            {"USRif02",2,98309,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_RF","Winter",true},
            {"USRif03",2,98309,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_RF","Assault_Vest",true},
            {"USRif05",2,98309,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_RF","Airborne",true},
            {"USSni01",2,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_Sniper","1941",false},
            {"USSni02",2,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_SN","Winter",true},
            {"USSni03",2,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_SN","Assault_Vest",true},
            {"USSni05",2,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_SN","Airborne",true},
            {"USSup01",2,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/1941/US_SupportRadio","1941",false},
            {"USSup02",2,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter/US_Winter_SP","Winter",true},
            {"USSup03",2,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Assault_Vest/US_Assault_vest_SP","Assault_Vest",true},
            {"USSup05",2,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Airborne/US_Airborne_SP","Airborne",true},
            {"RURif01",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_RF","M40",false},
            {"RURif04",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_RF","M40_W",true},
            {"RURif05",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_RF","M43_W",true},
            {"RURif06",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_RF","Camo_1",true},
            {"RURif07",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_RF_2","Camo_2",true},
            {"RURif08",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_RF","Camo_W",false},
            {"RUSup01",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_SP","M40",false},
            {"RUSup04",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_SP","M40_W",true},
            {"RUSup05",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_SP","M43_W",true},
            {"RUSup06",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_SP","Camo_1",true},
            {"RUSup07",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_SP_2","Camo_2",true},
            {"RUSup08",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_SP","Camo_W",false},
            {"RUMed01",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_ME","M40",false},
            {"RUMed04",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_ME","M40_W",true},
            {"RUMed05",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_ME","M43_W",true},
            {"RUMed06",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_ME","Camo_1",true},
            {"RUMed07",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_ME_2","Camo_2",true},
            {"RUMed08",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_ME","Camo_W",false},
            {"RUSni01",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_SN","M40",false},
            {"RUSni04",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_SN","M40_W",true},
            {"RUSni05",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_SN","M43_W",true},
            {"RUSni06",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_SN","Camo_1",true},
            {"RUSni07",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_SN_2","Camo_2",true},
            {"RUSni08",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_SN","Camo_W",false},
            {"RUAuto01",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_AR","M40",false},
            {"RUAuto04",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_AR","M40_W",true},
            {"RUAuto05",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_AR","M43_W",true},
            {"RUAuto06",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_AR","Camo_1",true},
            {"RUAuto07",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_AR_2","Camo_2",true},
            {"RUAuto08",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_AR","Camo_W",false},
            {"RUMG01",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_MG","M40",false},
            {"RUMG04",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_MG","M40_W",true},
            {"RUMG05",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_MG","M43_W",true},
            {"RUMG06",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_MG","Camo_1",true},
            {"RUMG07",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_MG_2","Camo_2",true},
            {"RUMG08",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_MG","Camo_W",false},
            {"RUOff01",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_OF","M40",false},
            {"RUOff04",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_OF","M40_W",true},
            {"RUOff05",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_OF","M43_W",true},
            {"RUOff06",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_OF","Camo_1",true},
            {"RUOff07",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_OF_2","Camo_2",true},
            {"RUOff08",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_OF","Camo_W",false},
            {"RUAss01",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_AS","M40",false},
            {"RUAss04",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_AS","M40_W",true},
            {"RUAss05",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_AS","M43_W",true},
            {"RUAss06",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_AS","Camo_1",true},
            {"RUAss07",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_AS_2","Camo_2",true},
            {"RUAss08",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_AS","Camo_W",false},
            {"RUEng01",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_EN","M40",false},
            {"RUEng04",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_EN","M40_W",true},
            {"RUEng05",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_EN","M43_W",true},
            {"RUEng06",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_EN","Camo_1",true},
            {"RUEng07",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_EN_2","Camo_2",true},
            {"RUEng08",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_EN","Camo_W",false},
            {"RUAT01",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/RUS_M40_AT","M40",false},
            {"RUAT04",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_W/RUS_Winter_M40_AT","M40_W",true},
            {"RUAT05",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_W/RUS_Winter_M43_AT","M43_W",true},
            {"RUAT06",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_1/RUS_Camo_AT","Camo_1",true},
            {"RUAT07",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_2/RUS_Camo_AT_2","Camo_2",true},
            {"RUAT08",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Camo/Camo_W/RUS_Camo_W_AT","Camo_W",false},
            {"RUCre01",4,100352,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Tanker/RUS_Tanker_TA","Tanker",false},
            {"RUTC01",4,20480,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Tanker/RUS_Tanker_TC","Tanker",false},
            {"RUCom01",4,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Commander/RUS_Commander","Commander",false},
            {"RUAuto09",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_AR","Vatnik_M40",true},
            {"RUAuto10",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_AR","Vatnik_M43",true},
            {"RUMG09",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_MG","Vatnik_M40",true},
            {"RUMG10",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_MG","Vatnik_M43",true},
            {"RUAss09",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_AS","Vatnik_M40",true},
            {"RUAss10",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_AS","Vatnik_M43",true},
            {"RUEng09",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_EN","Vatnik_M40",true},
            {"RUEng10",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_EN","Vatnik_M43",true},
            {"RUAT09",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_AT","Vatnik_M40",true},
            {"RUAT10",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_AT","Vatnik_M43",true},
            {"RUOff09",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_OF","Vatnik_M40",true},
            {"RUOff10",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_OF","Vatnik_M43",true},
            {"RURif09",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_RF","Vatnik_M40",true},
            {"RURif10",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_RF","Vatnik_M43",true},
            {"RUSup09",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_SP","Vatnik_M40",true},
            {"RUSup10",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_SP","Vatnik_M43",true},
            {"RUMed09",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_RF","Vatnik_M40",true},
            {"RUMed10",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_ME","Vatnik_M43",true},
            {"RUSni09",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M40/RUS_Vatnik_M40_SN","Vatnik_M40",true},
            {"RUSni10",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/Vatnik/Vatnik_M43/RUS_Vatnik_M43_SN","Vatnik_M43",true},
            {"RURif16",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_RF","M40_Cape",true},
            {"RURif17",4,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_RF","M43_Cape",true},
            {"RUSup16",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_SP","M40_Cape",true},
            {"RUSup17",4,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_SP","M43_Cape",true},
            {"RUMed16",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_ME","M40_Cape",true},
            {"RUMed17",4,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_ME","M43_Cape",true},
            {"RUSni16",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_SN","M40_Cape",true},
            {"RUSni17",4,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_SN","M43_Cape",true},
            {"RUAuto16",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_AR","M40_Cape",true},
            {"RUAuto17",4,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_AR","M43_Cape",true},
            {"RUMG16",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_MG","M40_Cape",true},
            {"RUMG17",4,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_MG","M43_Cape",true},
            {"RUAss16",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_AS","M40_Cape",true},
            {"RUAss17",4,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_AS","M43_Cape",true},
            {"RUEng16",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_EN","M40_Cape",true},
            {"RUEng17",4,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_EN","M43_Cape",true},
            {"RUAT16",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_AT","M40_Cape",true},
            {"RUAT17",4,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_AT","M43_Cape",true},
            {"RUOff16",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M40/M40_Cape/RUS_M40_cape_OF","M40_Cape",true},
            {"RUOff17",4,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/RUS/M43/M43_Cape/RUS_M43_cape_OF","M43_Cape",true},
            {"UKAT01",8,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_AT_SK","GB",false},
            {"UKAss01",8,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_AS_SK","GB",false},
            {"UKCom01",8,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_comm_SK","GB",false},
            {"UKCre01",40,120832,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_tanker_TA_SK","GB",false},
            {"UKTc02",40,20480,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_tanker_TC_SK","GB",true},
            {"UKEng01",8,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_EN_SK","GB",false},
            {"UKMed01",8,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_ME_SK","GB",false},
            {"UKMG01",8,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_MG_SK","GB",false},
            {"UKOff01",8,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_OF_SK","GB",false},
            {"UKRif01",8,98309,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_RF_SK","GB",false},
            {"UKSni01",8,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_SN_SK","GB",false},
            {"UKSup01",8,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/TPP_GB_P37_SP_SK","GB",false},
            {"USwAS08",2,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_AS","M43_Snow",false},
            {"USwEN09",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter_Refresh/US_SnowCoat_EN_Eq","Winter_Refresh",false},
            {"USSup08",2,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter_Refresh/US_SnowCoat_SP_Eq","Winter_Refresh",false},
            {"GerwAR09",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_AR","Smock_Snow",false},
            {"GerwAT09",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_AT","Smock_Snow",false},
            {"GerwAS09",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_AS","Smock_Snow",false},
            {"GerwEN09",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_EN","Smock_Snow",false},
            {"GerwME09",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_ME","Smock_Snow",false},
            {"GerwMG09",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_MG","Smock_Snow",false},
            {"GerwOF09",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_OF","Smock_Snow",false},
            {"GerwRF09",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_RF","Smock_Snow",false},
            {"GerwSP09",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/Smock_Snow/GER_Snow_smock_SPR","Smock_Snow",false},
            {"UK8thAR1",32,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_AR","Uniform",false},
            {"UK8thAs1",32,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_AS","Uniform",false},
            {"UK8thAT1",32,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_AT","Uniform",false},
            {"UK8thCo1",32,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_comm","Uniform",false},
            {"UK8thEn1",32,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_EN","Uniform",false},
            {"UK8thMe1",32,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_ME","Uniform",false},
            {"UK8thMG1",32,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_MG","Uniform",false},
            {"UK8thOf1",32,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_OF","Uniform",false},
            {"UK8thRf1",32,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_RF","Uniform",false},
            {"UK8thSn1",32,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_SN","Uniform",false},
            {"UK8thSu1",32,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GB/GB_Desert/Uniform/GB_Desert_SP","Uniform",false},
            {"DAKAs01",16,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_AS","DAK",false},
            {"DAKAT01",16,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_AT","DAK",false},
            {"DAKEn01",16,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_EN","DAK",false},
            {"DAKMe01",16,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_ME","DAK",false},
            {"DAKMG01",16,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_MG","DAK",false},
            {"DAKOf01",16,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_OF","DAK",false},
            {"DAKSu01",16,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_SPA","DAK",false},
            {"DAKRF01",16,99333,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/DAK/GER_DAK_RF","DAK",false},
            {"USwME09",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter_Refresh/US_SnowCoat_Eq_ME","Winter_Refresh",false},
            {"USw09",2,116439,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/Winter_Refresh/US_SnowCoat_Eq1","Winter_Refresh",false},
            {"USwAT08",2,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_AT","M43_Snow",false},
            {"USwEN08",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_EN","M43_Snow",false},
            {"USwME08",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_ME","M43_Snow",false},
            {"USwMG08",2,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_MG","M43_Snow",false},
            {"USwOF08",2,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_OF","M43_Snow",false},
            {"USwRF08",2,98309,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_RF","M43_Snow",false},
            {"USwSN08",2,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_SN","M43_Snow",false},
            {"USwSP08",2,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/US/M43_Snow/US_Winter_M43_SP","M43_Snow",false},
            {"GerwAR10",1,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_SPA","WinterPP",false},
            {"GerwAT10",1,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_AT","WinterPP",false},
            {"GerwAS10",1,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_AS","WinterPP",false},
            {"GerwEN10",1,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_EN","WinterPP",false},
            {"GerwME10",1,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_ME","WinterPP",false},
            {"GerwMG10",1,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_MG","WinterPP",false},
            {"GerwOF10",1,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_OF","WinterPP",false},
            {"GerwRF10",1,99329,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_RF","WinterPP",false},
            {"GerwSP10",1,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/GER/WinterPP/GER_WinterPP_SPR","WinterPP",false},
            {"CANAR01",64,4,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_AR","BattleDress37",false},
            {"CANTC02",64,4096,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/TankerOveralls/CAN_TankerOveralls_OF_SK","TankerOveralls",false},
            {"CANCR02",64,2048,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/TankerOveralls/CAN_TankerOveralls_SK","TankerOveralls",false},
            {"CANCOM03",64,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/ComBattleDress/CAN_ComBattleDress","ComBattleDress",false},
            {"CANAS01",64,2,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_AS","BattleDress37",false},
            {"CANAT01",64,128,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_AT","BattleDress37",false},
            {"CANEN01",64,256,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_EN","BattleDress37",false},
            {"CANME01",64,8,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_ME","BattleDress37",false},
            {"CANMG01",64,64,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_MG","BattleDress37",false},
            {"CANOF01",64,16912,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_OF","BattleDress37",false},
            {"CANRF01",64,98305,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_RF","BattleDress37",false},
            {"CANSN01",64,1024,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_SN","BattleDress37",false},
            {"CANSP01",64,32,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/CAN/BattleDress37/CAN_TP_Battledress37_SP","BattleDress37",false},
        },
        Helmet={
            {"GerRYG01",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany/Heer_44_Assault/Mesh/Ger_Assault_Helmet_SM","field",true},
            {"GerRif01",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany/Heer_44_Rifleman/Gear/GER_Heer_44_Rifleman_Helmet","field",false},
            {"GerCre01",17,120832,"/Game/HLL/Characters/SK_Mesh/TPP/Germany/Heer_44_Crewman/Gear/TPP_Ger_Crewman_Helmet_SM","field",false},
            {"USAss01",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US/US_Assault/Mesh/US_Assault_Helmet","field",false},
            {"USOff01",2,25104,"/Game/HLL/Characters/SK_Mesh/TPP/US/US_Officer/Mesh/US_Officer_Helmet_SM","field",true},
            {"USCre01",2,120832,"/Game/HLL/Characters/SK_Mesh/TPP/US/US_Crewman/Gear/TPP_US_Crewman_Helmet_SM","field",false},
            {"Ger01",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_01","covered0",true},
            {"Ger02",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_02","covered0",true},
            {"Ger03",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_03","covered0",true},
            {"Ger04",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_04","covered1",true},
            {"Ger05",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_05","covered1",true},
            {"Ger06",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_06","covered1",true},
            {"Ger07",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_07","covered2",true},
            {"Ger08",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_08","covered2",true},
            {"Ger09",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_09","covered2",true},
            {"Ger10",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_10","covered3",true},
            {"Ger11",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_11","covered3",true},
            {"Ger12",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_12","covered3",true},
            {"Ger13",1,17424,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_13","covered4",true},
            {"Ger14",1,1040,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_14","covered4",true},
            {"Ger15",1,1040,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_U3/SM_HelmetGER_U3_15","covered4",true},
            {"Ger21",1,101871,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/SoftCapsGER/SM_GER_Hat_01","cap",true},
            {"Ger22",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/SoftCapsGER/SM_GER_Hat_03","cap",false},
            {"Ger23",17,29200,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/SoftCapsGER/SM_GER_Hat_02","cap",true},
            {"Ger24",1,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/HelmetGER_Fallshirmjager/Fallshirmjager_Helmet_SM","field",true},
            {"US01",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_01","winter",true},
            {"US02",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_02","winter",true},
            {"US03",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_03","winter",true},
            {"US04",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_04","winter",true},
            {"US05",2,256,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_05","winter",true},
            {"US06",2,16896,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_06","winter",true},
            {"US07",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_07","winter",true},
            {"US08",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_08","winter",true},
            {"US09",2,8,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/US_Helmet_Winter_09","winter",true},
            {"US10",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Paratroopers/SM_US_helmet_paratrooper02_netting","net",true},
            {"US11",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Paratroopers/SM_US_helmet_para02_camo","camo",true},
            {"US12",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Paratroopers/SM_US_helmet_para02_netting_bandage","net",true},
            {"US13",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Paratroopers/SM_US_helmet_para02_camo_bandage","camo",true},
            {"US14",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/SoftCapsUS/SM_US_hat_01","cap",true},
            {"US15",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/SoftCapsUS/SM_US_hat_02","cap",true},
            {"US20",2,124927,"/Game/HLL/Characters/SK_Mesh/TPP/US_Gear/HelmetUS_Winterpack/TPP_US_Helmet_W","winter",false},
            {"RU01",4,124927,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Helmet/RUS_Helmet_01_SM","field",false},
            {"RU01W",4,124927,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Helmet/RUS_Helmet_01_W_SM","winter",false},
            {"RU02",4,124927,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Helmet/RUS_Helmet_02_SM","field",true},
            {"RU02W",4,124927,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Helmet/RUS_Helmet_02_W_SM","winter",true},
            {"RU03",4,124927,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Helmet/RUS_Helmet_03_SM","field",true},
            {"RU05",4,29200,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Officer_Cap_02_SM","cap",true},
            {"RU06",4,29200,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Officer_Cap_03_SM","cap",true},
            {"RU07",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Hat_04_SM","cap",true},
            {"RU08",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Hat_05_SM","cap",true},
            {"RU09",4,29200,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Side_Cap_01_SM","cap",true},
            {"RU10",4,101871,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Side_Cap_02_SM","cap",true},
            {"RUCre01",4,120832,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/TankerHelmet/RUS_Tanker_Helmet_SM","field",false},
            {"UK01",40,116735,"/Game/HLL/Characters/SK_Mesh/TPP/GB_Gear/SM_GB_Helmet_net","net",false},
            {"UK02",40,120832,"/Game/HLL/Characters/SK_Mesh/TPP/GB_Gear/SM_GB_beret_Tanker","field",false},
            {"UK03",40,25104,"/Game/HLL/Characters/SK_Mesh/TPP/GB_Gear/SM_GB_V_cap_GB_V_cap","cap",false},
            {"UK07",8,124927,"/Game/HLL/Characters/SK_Mesh/TPP/GB_Gear/SM_GB_Helmet_cover_01","field",true},
            {"RU12",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Ushanka_W_a_SM","cap",true},
            {"RU13",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/RUS_Gear/Hats/RUS_Ushanka_W_b_SM","cap",true},
            {"UK8th01",32,124927,"/Game/HLL/Characters/SK_Mesh/TPP/GB_Gear/SM_GB_Desert_Helm","field",false},
            {"UK8th02",32,124927,"/Game/HLL/Characters/SK_Mesh/TPP/GB_Gear/SM_GB_Helmet_cover_02","field",false},
            {"GerDAK01",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/Ger_DAK_Headgear/Cap_Variations/GER_DAK_Cap_GogglesUp_SK","cap",false},
            {"GerDAK02",16,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/Ger_DAK_Headgear/Helmet_variations/GER_DAK_Helmet_SK","field",false},
            {"GerDAK03",16,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/Ger_DAK_Headgear/Helmet_variations/GER_DAK_Helmet_SK","field",false},
            {"GerDAK04",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Germany_Gear/Ger_DAK_Headgear/Cap_Variations/GER_DAK_Cap_SK","cap",false},
            {"GerDAK07",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Gear/GER_21st_Panzer/SM_GER_21st_Panzer_sideCap","cap",false},
            {"GerDAK08",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Gear/GER_21st_Panzer/SM_GER_21st_Panzer_sideCap","cap",false},
            {"CAN_01",64,124927,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Gear/CAN/MK3Helmet/SM_CAN_Mk3Helmet_Base","field",false},
            {"CAN_02",64,6144,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Gear/CAN/Beret/SM_CAN_Tanker_Beret","field",false},
            {"CAN_03",64,8192,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Gear/CAN/PeakedCap/SM_CAN_PeakedCap_Helmet","cap",false},
        },
        Head={
            {"US_01",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_06","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_06",false},
            {"US_02",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_05","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_05",true},
            {"US_03",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_02","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_02",true},
            {"US_04",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_01","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_01",true},
            {"US_05",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_03","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_03",true},
            {"US_06",2,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_04","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/US/US_head_04",true},
            {"GE_01",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_06","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_06",false},
            {"GE_02",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_05","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_05",true},
            {"GE_03",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_01","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_01",true},
            {"GE_04",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_02","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_02",true},
            {"GE_05",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_03","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_03",true},
            {"GE_06",1,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_04","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_head_04",true},
            {"RU_01",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_01","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_01",false},
            {"RU_02",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_02","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_02",true},
            {"RU_03",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_03","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_03",true},
            {"RU_04",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_04","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_04",true},
            {"RU_05",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_05","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_05",true},
            {"RU_06",4,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_06","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/RUS/RUS_head_06",true},
            {"UK_01",8,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head01_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head01_SK",false},
            {"UK_02",8,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head02_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head02_SK",true},
            {"UK_03",8,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head03_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head03_SK",true},
            {"UK_04",8,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head04_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head04_SK",true},
            {"UK_05",8,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head05_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head05_SK",true},
            {"UK_06",8,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head06_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head06_SK",true},
            {"DAK_01",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_06_DAK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_06_DAK",false},
            {"DAK_02",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_05_DAK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_05_DAK",true},
            {"DAK_03",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_01_DAK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_01_DAK",true},
            {"DAK_04",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_02_DAK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_02_DAK",true},
            {"DAK_05",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_03_DAK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_03_DAK",true},
            {"DAK_06",16,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_04_DAK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GER/GER_Head_04_DAK",true},
            {"BRIT8_01",32,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_01_Tobruk","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_01_Tobruk",false},
            {"BRIT8_02",32,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_02_Tobruk","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_02_Tobruk",true},
            {"BRIT8_03",32,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_03_Tobruk","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_03_Tobruk",true},
            {"BRIT8_04",32,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_04_Tobruk","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_04_Tobruk",true},
            {"BRIT8_05",32,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head05_SK","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head05_SK",true},
            {"BRIT8_06",32,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_06_Tobruk","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/GB/GB_Head_06_Tobruk",true},
            {"CAN_01",64,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/CAN/Can_Head_01","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/CAN/Can_Head_01",false},
            {"CAN_02",64,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/CAN/Can_Head_02","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/CAN/Can_Head_02",false},
            {"CAN_03",64,131071,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/CAN/Can_Head_05","/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Heads/V3/CAN/Can_Head_05",false},
        },
    }
end

local function create(g,gm,cls,pose,owner,policy)
    assert(obj(cls),"class unavailable")
    local o=g:BeginDeferredActorSpawnFromClass(gm,cls,pose,policy or 1,owner)
    if obj(o) then return o end
end
local function finish(g,actor,pose)
    local done=g:FinishSpawningActor(actor,pose)
    assert(obj(done) and same(actor,done),"spawn did not finish")
    return done
end
local function identify(b,bot,ps)
    assert(kind(ps,"/Script/HLL.ShooterPlayerState") and id(ps)~=b.human,"non-NPC PlayerState")
    assert(not b.roster[id(ps)] or b.roster[id(ps)]==bot,"duplicate AI state")
    ps.bIsABot=true
    ps.bOnlySpectator=false;ps.bIsSpectator=false;ps.bIsInactive=false
    b.roster[id(ps)]=bot;bot.ps=ps
    ps.PlayerNamePrivate=bot.tag
    if not bot.playerNumber then bot.playerNumber=60000+bot.num end
    ps.PlayerId=bot.playerNumber
    if bot.roleName=="AntiTank" then
        bot.loadoutId=resolveAntiTankLoadoutId(b,bot.team,b.opt and b.opt.ForbidAiAtWeapons==1)
    elseif bot.roleName=="HeavyMachineGunner" then
        local fi=effectiveFactionInfo(b,bot.team)
        bot.loadoutId=fi.mg42 and 1 or 0
    end
    local info=ps.RepPlayerInfo
    info.PlayerTeam=bot.team;info.PlayerRole=bot.roleId or b.role;info.LoadoutID=bot.loadoutId or 0
    assert(ps.bIsABot and who(ps)==bot.team,"team assignment lost")
end
local function popAIPool(b,team)
    local pools=b and b.aiPool
    local pool=pools and pools[team]
    if not pool then return nil end
    while #pool>0 do
        local ai=table.remove(pool)
        if liveObj(b,ai) and kind(ai,"/Script/HLL.ShooterAIController") and not kind(ai,"/Script/Engine.PlayerController") then
            pcall(function() ai:SetActorTickEnabled(true) end)
            pcall(function() if obj(ai:K2_GetPawn()) then ai:UnPossess() end end)
            pcall(function() if not liveObj(b,ai.PlayerState) then ai.PlayerState=nil end end)
            return ai
        end
    end
    return nil
end
local function officer(b,bot,g,gm,st,pose)
    if not controlled(bot) then
        bot.stage="AI"
        local a=popAIPool(b,bot.team)
        if a then
            bot.ai=a;bot.owner=id(a)
            assert(controlled(bot),"unexpected pooled controller")
            bot.black=nil
        else
            local cls=obj(b.clsAI) and b.clsAI or findClass("/Script/HLL.ShooterAIController")
            if obj(cls) then b.clsAI=cls end
            a=assert(create(g,gm,cls,pose,nil),"AI creation failed")
            bot.ai=a;bot.owner=id(a)
            assert(controlled(bot),"unexpected controller")
            if b.births<2 then note(bot.tag.." AI initialized "..short(a)) end
            a.bWantsPlayerState=true
            finish(g,a,pose)
            bot.black=nil
        end
    end
    local ai=bot.ai
    if controlled(bot) and obj(ai:K2_GetPawn()) then
        ai:UnPossess()
    end
    assert(controlled(bot) and not obj(ai:K2_GetPawn()),"AI slot occupied")
    bot.stage="PlayerState"
    local ps=ai.PlayerState
    if not liveObj(b,ps) then
        pcall(function() ai.PlayerState=nil end)
        ps=assert(create(g,gm,gm.PlayerStateClass,pose,ai),"AI PlayerState creation failed")
        identify(b,bot,ps)
        finish(g,ps,pose)
        ai.PlayerState=ps
    end
    assert(same(ps:GetOwner(),ai),"foreign PlayerState")
    identify(b,bot,ps)
    ps.PlayingState=0
    -- Let GameState register it first. Never reinsert a state the engine already sees.
    bot.row=register(st.PlayerArray,ps)
    bot.controllerRow=register(gm.BotControllers,ai)
    if b.births==0 then note("AI state "..short(ai).." state="..short(ps).." row="..bot.row) end
end

local function ref(b,path,class)
    if not b.assets then b.assets={} end
    local cacheKey=class and (path.."#C") or path
    local o=b.assets[cacheKey]
    if o==false then return nil end
    if not obj(o) then
        o=shapeAsset(path,class)
        if obj(o) then b.assets[cacheKey]=o else b.assets[cacheKey]=false end
    end
    return o
end
-- Keep only references to shipped non-store rows. No account/profile writes.
local Looks=(function()
    local catalog=ordinaryIndex()
    local byName={}
    for cat,rows in pairs(catalog) do
        byName[cat]={}
        for _,r in ipairs(rows) do byName[cat][r[1]:lower()]=r end
    end
    local function faction(team,map,b)
        return effectiveFactionInfo(b,team,map).mask
    end
    local function eligible(r,f,role)
        return r and type(role)=="number" and role>=0 and role<=16 and (r[2]&f)~=0 and (r[3]&(1<<role))~=0
    end
    local function lookup(cat,key,team,map,role,b)
        local r=byName[cat] and byName[cat][key:lower()]
        if eligible(r,faction(team,map,b),role) then return r end
    end
    local function pick(cat,f,role,used)
        local score,choices
        for _,r in ipairs(catalog[cat]) do
            if eligible(r,f,role) then
                -- Parts carrying different IDs sometimes use the same mesh.
                -- Vary the silhouette before another copy of the same family.
                local rank=(used.mesh[r[4]] or 0)*10+(used.family[r[5]] or 0)
                if not score or rank<score then score=rank;choices={} end
                if rank==score then choices[#choices+1]=r end
            end
        end
        if not choices then return end
        local r=choices[math.random(#choices)]
        used.mesh[r[4]]=(used.mesh[r[4]] or 0)+1
        used.family[r[5]]=(used.family[r[5]] or 0)+1
        return r
    end
    local cats={"Uniform","Head","Helmet"}
    local gerUniformFams={"Heer_Summer","Heer_Winter","Smock_Summer","Smock_Winter","Fallshirmjager","Smock_Snow","WinterPP"}
    local gerHelmetIds={"GerRif01","GerRYG01","Ger01","Ger04","Ger07","Ger10","Ger24","Ger22","Ger21"}
    local dakHelmetIds={"GerDAK02","GerDAK01","GerDAK04","GerDAK07"}
    local usUniformFams={"1941","Winter","Assault_Vest","Airborne","M43_Snow","Winter_Refresh"}
    local usHelmetIds={"USAss01","US10","US11","US12","US20","US02","US14"}
    local rusUniformFams={"M40","M40_W","M43_W","Vatnik_M40","Vatnik_M43","M40_Cape","M43_Cape","Camo_1","Camo_2","Camo_W"}
    local rusHelmetIds={"RU01","RU02","RU01W","RU12","RU13","RU09","RU07"}
    local gbHelmetIds={"UK01","UK07","UK03"}
    local gbDesertHelmetIds={"UK8th01","UK8th02","UK01"}
    local tankerHelmetByFac={[1]="GerCre01",[2]="USCre01",[4]="RUCre01",[8]="UK02",[16]="GerCre01",[32]="UK02",[64]="CAN_02"}
    local function pickByIdx(arr,zeroIdx)
        local i=math.floor(tonumber(zeroIdx) or 0)+1
        if i<1 then i=1 elseif i>#arr then i=#arr end
        return arr[i]
    end
    local function pickUnified(f,roleId,num,opt,team,civilWar)
        local out={}
        local isTanker=(roleId==11 or roleId==12)
        if isTanker then
            local fallbackTanker
            for _,r in ipairs(catalog.Uniform) do
                if (r[2]&f)~=0 and (r[5]=="Tanker" or r[5]=="Tankers" or r[5]=="TankerOveralls" or (r[3]&(1<<roleId))~=0) then
                    if r[6]==false and (r[3]&(1<<roleId))~=0 then out.Uniform=r;break end
                    if not fallbackTanker and (r[3]&(1<<roleId))~=0 then fallbackTanker=r end
                end
            end
            if not out.Uniform then out.Uniform=fallbackTanker end
            local tid=tankerHelmetByFac[f]
            if tid and byName.Helmet[tid:lower()] and (byName.Helmet[tid:lower()][2]&f)~=0 then
                out.Helmet=byName.Helmet[tid:lower()]
            end
        else
            local cwShift=(civilWar and team==2)
            local wantFam
            if f==1 then
                local gi=math.floor(tonumber(opt.GerUniform) or 0)
                if cwShift then gi=(gi+2)%#gerUniformFams end
                wantFam=pickByIdx(gerUniformFams,gi)
            elseif f==2 then
                local ui=math.floor(tonumber(opt.UsUniform) or 0)
                if cwShift then ui=(ui+3)%#usUniformFams end
                wantFam=pickByIdx(usUniformFams,ui)
            elseif f==4 then
                local ri=math.floor(tonumber(opt.RusUniform) or 0)
                if cwShift then ri=(ri+5)%#rusUniformFams end
                wantFam=pickByIdx(rusUniformFams,ri)
            elseif f==8 then wantFam="GB"
            elseif f==16 then wantFam="DAK"
            elseif f==32 then wantFam="Uniform"
            elseif f==64 then wantFam="BattleDress37" end
            local modFam,modHat,modHead=nil,nil,nil
            if ModHost and ModHost.active then
                modFam,modHat,modHead=ModHost.getOutfitOverride(team,roleId)
                if modFam and #modFam>0 then wantFam=modFam end
            end
            local famFallback
            local roleBit=(type(roleId)=="number" and roleId>=0 and roleId<=16) and (1<<roleId) or 1
            for _,r in ipairs(catalog.Uniform) do
                if (r[2]&f)~=0 and r[5]==wantFam then
                    if not famFallback then famFallback=r end
                    if (r[3]&roleBit)~=0 then out.Uniform=r;break end
                end
            end
            if not out.Uniform then out.Uniform=famFallback end
            local wantHat
            if modHat and #modHat>0 then
                wantHat=modHat
            elseif f==1 then
                local gh=math.floor(tonumber(opt.GerHelmet) or 0)
                if cwShift then gh=(gh+2)%#gerHelmetIds end
                wantHat=pickByIdx(gerHelmetIds,gh)
            elseif f==2 then
                local uh=math.floor(tonumber(opt.UsHelmet) or 0)
                if cwShift then uh=(uh+2)%#usHelmetIds end
                wantHat=pickByIdx(usHelmetIds,uh)
            elseif f==4 then
                local rh=math.floor(tonumber(opt.RusHelmet) or 0)
                if cwShift then rh=(rh+2)%#rusHelmetIds end
                wantHat=pickByIdx(rusHelmetIds,rh)
            elseif f==8 then
                local bh=math.floor(tonumber(opt.GbHelmet) or 0)
                if cwShift then bh=(bh+1)%#gbHelmetIds end
                wantHat=pickByIdx(gbHelmetIds,bh)
            elseif f==16 then
                local dh=math.floor(tonumber(opt.DakHelmet) or 0)
                if cwShift then dh=(dh+1)%#dakHelmetIds end
                wantHat=pickByIdx(dakHelmetIds,dh)
            elseif f==32 then
                local dh=math.floor(tonumber(opt.GbDesertHelmet) or 0)
                if cwShift then dh=(dh+1)%#gbDesertHelmetIds end
                wantHat=pickByIdx(gbDesertHelmetIds,dh)
            elseif f==64 then wantHat="CAN_01" end
            local hr=wantHat and byName.Helmet[wantHat:lower()]
            if hr and (hr[2]&f)~=0 then out.Helmet=hr end
        end
        if not out.Uniform then
            for _,r in ipairs(catalog.Uniform) do
                if (r[2]&f)~=0 and r[6]==false then out.Uniform=r;break end
            end
        end
        if not out.Helmet then
            for _,r in ipairs(catalog.Helmet) do
                if (r[2]&f)~=0 and r[6]==false then out.Helmet=r;break end
            end
        end
        if ModHost and ModHost.active then
            local _,_,mHead=ModHost.getOutfitOverride(team,roleId)
            if mHead and #mHead>0 then
                local hr=byName.Head[mHead:lower()]
                if hr then out.Head=hr end
            end
        end
        if not out.Head then
            local heads={}
            for _,r in ipairs(catalog.Head) do
                if (r[2]&f)~=0 then heads[#heads+1]=r end
            end
            if #heads>0 then
                local hm=math.floor(tonumber(opt.BotHeadMode) or 0)
                if hm<=0 then
                    local idx=((tonumber(num) or 1)-1)%#heads+1
                    out.Head=heads[idx]
                else
                    out.Head=heads[math.min(hm,#heads)]
                end
            end
        end
        return out
    end
    local function plan(b,s,map)
        if s.outfit then return s.outfit end
        local f=faction(s.team,map,b)
        local opt=b.opt or {}
        if (opt.UniformMode or 0)==0 or not s.unit or not (b.sections and b.sections[s.team] and b.sections[s.team][s.unit]) then
            s.outfit=pickUnified(f,s.roleId or 0,s.num or 1,opt,s.team,isCivilWarMatch(b,map))
            return s.outfit
        end
        local q=b.sections[s.team][s.unit]
        local used={}
        for _,cat in ipairs(cats) do used[cat]={mesh={},family={}} end
        for _,member in ipairs(q.members) do
            if member.outfit then
                for _,cat in ipairs(cats) do
                    local r=member.outfit[cat]
                    if r then
                        used[cat].mesh[r[4]]=(used[cat].mesh[r[4]] or 0)+1
                        used[cat].family[r[5]]=(used[cat].family[r[5]] or 0)+1
                    end
                end
            else
                local assigned={}
                for _,cat in ipairs(cats) do
                    local r=pick(cat,f,member.roleId,used[cat])
                    if r then assigned[cat]=r end
                end
                member.outfit=assigned
            end
        end
        return s.outfit
    end
    local function model(o,cat,preview)
        if cat=="Head" then return o.HeadMesh end
        if cat=="Helmet" then return preview and o.HelmetMesh or o.Helmet end
        return preview and o.UniformMesh or o.Mesh
    end
    local function apply(o,outfit,cache,preview,strict,wantReport)
        local needReport=(wantReport~=false)
        local report,changes,verified=needReport and {} or nil,0,0
        for _,cat in ipairs(cats) do
            local row=outfit[cat]
            if row then
                local c=model(o,cat,preview)
                local mesh=ref(cache,row[4])
                local stat=cat=="Helmet"
                if obj(c) and (not strict or same(c:GetOwner(),o))
                    and kind(mesh,stat and "/Script/Engine.StaticMesh" or "/Script/Engine.SkeletalMesh") then
                    local cur=stat and c.StaticMesh or c.SkeletalMesh
                    local matched=same(cur,mesh)
                    if not matched then
                        if stat then c:SetStaticMesh(mesh) else
                            -- Keep bReinitPose=false on live pawns so cosmetic swaps share SK_Mannequin without destroying AnimScriptInstance mid-stride!
                            c:SetSkeletalMesh(mesh,preview==true)
                            if cat=="Uniform" and not preview and not obj(read(function()return c.PhysicsAssetOverride end))
                                and not obj(read(function()return mesh.PhysicsAsset end)) then
                                local phys=ref(cache,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/TPP_PhysicsAssetV3")
                                if kind(phys,"/Script/Engine.PhysicsAsset") then read(function()c:SetPhysicsAsset(phys,true)end) end
                            end
                        end
                        changes=changes+1
                        cur=stat and c.StaticMesh or c.SkeletalMesh
                        matched=same(cur,mesh)
                    end
                    if matched then verified=verified+1 end
                    if needReport then report[#report+1]=row[1]..":"..short(cur) end
                elseif needReport then
                    report[#report+1]=row[1]..":unavailable"
                end
            end
        end
        return verified,needReport and table.concat(report,"/") or "",changes
    end
    local function inspect(b,s,now)
        if not s.outfit or now<(s.checkDress or 0) or not ownsLife(b,s,s.pawn) then return end
        local age=now-s.born
        s.checkDress=now+(age<1.5 and .25 or (3.7+s.num%8*.33))
        if (s.dressRetries or 0)>=4 then return end
        local n,report,restored=apply(s.pawn,s.outfit,b,false,true)
        if ModHost and ModHost.active then
            pcall(ModHost.stylePawn,b.state,s.pawn,s.team)
        end
        if restored>0 then
            s.dressRetries=(s.dressRetries or 0)+1
            s.poseAt=now;s.calibration=nil;s.setSeen=nil
        end
        if s.dressReport~=report or restored>0 or (age>=1 and not s.dressProof) then
            s.dressReport=report;s.appearance=report
            if age>=1 then s.dressProof=true end
            if (b.wornLifeLogCount or 0)<5 then
                b.wornLifeLogCount=(b.wornLifeLogCount or 0)+1
                note(("%s worn life=%d age=%.1f verified=%d/3 corrected=%d %s"):format(s.tag,s.life,age,n,restored,report))
            end
        end
    end
    local gerWeaps={
        "Weap_Kar98_V2","Weap_Kar98_Sniper_V2","Weap_Kar98_Schiessbecher_RF","Weap_Kar98_Schiessbecher_Medic","Weap_Kar98_SchiessbecherBase",
        "Weap_G43_V2","Weap_FG42","Weap_FG42_Scoped","Weap_MP40_V2","Weap_STG44_V2",
        "Weap_MG42_V2","Weap_MG34_V2","Weap_PanzerSchreck_V2","Weap_Flammenwefer41_V2",
        "Weap_LugerP08_V2","Weap_P38_V2"
    }
    local usWeaps={
        "Weap_Garand_V2","Weap_Garand_V2_M7","Weap_Garand_V2_M7_RF","Weap_Garand_V2_M7_Medic",
        "Weap_M1Carbine_V2","Weap_M1903A3Springfield","Weap_M1903Springfield_Sniper_V2","Weap_Winchester_1897",
        "Weap_Thompson_V2","Weap_M3GreaseGun_V2","Weap_BAR_V2","Weap_BAR_V2_BiPod",
        "Weap_M1919_V2","Weap_Bazooka_V2","Weap_M22FlameThrower_V2","Weap_M1911_V2"
    }
    local rusWeaps={
        "Weap_MosinNagant_9130_V2","Weap_MosinNagant_M38_V2","Weap_MosinNagant_M1891_V2","Weap_MosinNagant_9130_Sniper_V2","Weap_MosinNagant_Base",
        "Weap_SVT40_V2","Weap_SVT40_Sniper_V2","Weap_PPSH41_V2","Weap_PPSH41_Drum_V2",
        "Weap_DP-27","Weap_PTRS41_V2","Weap_Bazooka_V2",
        "Weap_Tokarev_TT33","Weap_NagantM1895_V2"
    }
    local ukWeaps={
        "Weap_LeeEnfieldNo4Mk1","Weap_LeeEnfieldNo4Mk1_Sniper","Weap_LeeEnfield","Weap_LeeEnfield_Carbine","Weap_LeeEnfield_Sniper",
        "Weap_SMLE_No1mk3","Weap_SMLE_No1mk3_EY_DischargerBase","Weap_SMLE_No1mk3_EY_Discharger_Medic","Weap_SMLE_No1mk3_EY_Discharger_RF",
        "Weap_StenGun","Weap_StenGun_MK5","Weap_StenGun_Can","Weap_Lanchester",
        "Weap_GB_M1928A1_Thompson","Weap_GB_M1928A1_Thompson_B","Weap_GB_M1928A1_Thompson_Drum","Weap_GB_M1928A1_Thompson_Drum_B",
        "Weap_BrenGun","Weap_LewisGun","Weap_PIAT","Weap_BoysATRifle","Weap_Bazooka_V2",
        "Weap_WebleyMKVI","Weap_EnfieldNo2_Mk1"
    }
    local factionWeapons={[1]=gerWeaps,[16]=gerWeaps,[2]=usWeaps,[4]=rusWeaps,[8]=ukWeaps,[32]=ukWeaps,[64]=ukWeaps}
    local factionWeaponSet={}
    local allFactionFirearms={}
    for mask,list in pairs(factionWeapons) do
        local set={}
        for _,wn in ipairs(list) do
            local lk=wn:lower()
            set[lk]=true
            allFactionFirearms[lk]=true
        end
        factionWeaponSet[mask]=set
    end
    local roleWeaponsByMask={
        [1]={
            HeavyMachineGunner={"Weap_MG42_V2","Weap_MG34_V2"},
            AutomaticRifleman={"Weap_STG44_V2","Weap_FG42","Weap_MP40_V2"},
            Assault={"Weap_MP40_V2","Weap_STG44_V2","Weap_G43_V2"},
            Officer={"Weap_MP40_V2","Weap_G43_V2","Weap_Kar98_V2"},
            AntiTank={"Weap_Kar98_V2","Weap_MP40_V2"},
            Medic={"Weap_Kar98_V2","Weap_G43_V2"},
            Support={"Weap_Kar98_V2","Weap_G43_V2"},
            Engineer={"Weap_Kar98_V2","Weap_G43_V2"},
            Rifleman={"Weap_Kar98_V2","Weap_G43_V2"},
        },
        [2]={
            HeavyMachineGunner={"Weap_M1919_V2","Weap_BAR_V2"},
            AutomaticRifleman={"Weap_BAR_V2","Weap_Thompson_V2"},
            Assault={"Weap_Thompson_V2","Weap_M3GreaseGun_V2","Weap_Garand_V2"},
            Officer={"Weap_Thompson_V2","Weap_M1Carbine_V2","Weap_Garand_V2"},
            AntiTank={"Weap_Garand_V2","Weap_M1Carbine_V2"},
            Medic={"Weap_M1Carbine_V2","Weap_Garand_V2"},
            Support={"Weap_Garand_V2","Weap_M1Carbine_V2"},
            Engineer={"Weap_Garand_V2","Weap_M1Carbine_V2"},
            Rifleman={"Weap_Garand_V2","Weap_M1Carbine_V2"},
        },
        [4]={
            HeavyMachineGunner={"Weap_DP-27","Weap_PPSH41_Drum_V2"},
            AutomaticRifleman={"Weap_SVT40_V2","Weap_PPSH41_Drum_V2","Weap_PPSH41_V2"},
            Assault={"Weap_PPSH41_V2","Weap_PPSH41_Drum_V2","Weap_SVT40_V2"},
            Officer={"Weap_PPSH41_V2","Weap_SVT40_V2","Weap_MosinNagant_M38_V2"},
            AntiTank={"Weap_MosinNagant_M38_V2","Weap_MosinNagant_9130_V2"},
            Medic={"Weap_MosinNagant_M38_V2","Weap_MosinNagant_9130_V2"},
            Support={"Weap_MosinNagant_M38_V2","Weap_MosinNagant_9130_V2"},
            Engineer={"Weap_MosinNagant_M38_V2","Weap_MosinNagant_9130_V2"},
            Rifleman={"Weap_MosinNagant_9130_V2","Weap_MosinNagant_M1891_V2"},
        },
        [8]={
            HeavyMachineGunner={"Weap_LewisGun","Weap_BrenGun"},
            AutomaticRifleman={"Weap_BrenGun","Weap_StenGun"},
            Assault={"Weap_StenGun","Weap_Lanchester","Weap_GB_M1928A1_Thompson"},
            Officer={"Weap_StenGun","Weap_Lanchester","Weap_LeeEnfieldNo4Mk1"},
            AntiTank={"Weap_LeeEnfieldNo4Mk1","Weap_SMLE_No1mk3"},
            Medic={"Weap_LeeEnfieldNo4Mk1","Weap_SMLE_No1mk3"},
            Support={"Weap_LeeEnfieldNo4Mk1","Weap_SMLE_No1mk3"},
            Engineer={"Weap_LeeEnfieldNo4Mk1","Weap_SMLE_No1mk3"},
            Rifleman={"Weap_LeeEnfieldNo4Mk1","Weap_SMLE_No1mk3"},
        },
        [32]={
            HeavyMachineGunner={"Weap_LewisGun","Weap_BrenGun"},
            AutomaticRifleman={"Weap_BrenGun","Weap_GB_M1928A1_Thompson"},
            Assault={"Weap_GB_M1928A1_Thompson","Weap_StenGun","Weap_Lanchester"},
            Officer={"Weap_GB_M1928A1_Thompson","Weap_StenGun","Weap_SMLE_No1mk3"},
            AntiTank={"Weap_SMLE_No1mk3","Weap_LeeEnfieldNo4Mk1"},
            Medic={"Weap_SMLE_No1mk3","Weap_LeeEnfieldNo4Mk1"},
            Support={"Weap_SMLE_No1mk3","Weap_LeeEnfieldNo4Mk1"},
            Engineer={"Weap_SMLE_No1mk3","Weap_LeeEnfieldNo4Mk1"},
            Rifleman={"Weap_SMLE_No1mk3","Weap_LeeEnfieldNo4Mk1"},
        },
    }
    roleWeaponsByMask[16]=roleWeaponsByMask[1]
    roleWeaponsByMask[64]=roleWeaponsByMask[8]
    local atLauncherByMask={
        [1]={"Weap_PanzerSchreck_V2"},
        [16]={"Weap_PanzerSchreck_V2"},
        [2]={"Weap_Bazooka_V2"},
        [4]={"Weap_Bazooka_V2"},
        [8]={"Weap_PIAT","Weap_Bazooka_V2"},
        [32]={"Weap_PIAT","Weap_Bazooka_V2"},
        [64]={"Weap_PIAT","Weap_Bazooka_V2"},
    }
    local function isFactionWeapon(wKey,facMask,roleName,isPrimary)
        if type(wKey)~="string" or wKey=="" then return false end
        local lk=wKey:lower()
        local set=factionWeaponSet[facMask]
        if not set then return true end
        if isPrimary and lk=="weap_bazooka_v2" and facMask~=2 then return false end
        if lk=="weap_bazooka_v2" and (facMask==4 or facMask==8 or facMask==32 or facMask==64) then
            return roleName=="AntiTank"
        end
        return set[lk]==true
    end
    local function isKnownFirearm(wKey)
        if type(wKey)~="string" or wKey=="" then return false end
        return allFactionFirearms[wKey:lower()]==true
    end
    local function roleWeaponCandidates(fi,roleName)
        local mask=fi and fi.mask or 1
        local tbl=roleWeaponsByMask[mask] or roleWeaponsByMask[1]
        return tbl[roleName or "Rifleman"] or tbl.Rifleman or {fi and fi.weapon or "Weap_Kar98_V2"}
    end
    local function atLauncherCandidates(fi)
        local mask=fi and fi.mask or 1
        return atLauncherByMask[mask] or {"Weap_Bazooka_V2"}
    end
    local function collectActivePaths(b,map)
        local queue,seen={},{}
        local function push(path,isClass)
            if type(path)~="string" or path=="" then return end
            local k=isClass and (path.."#C") or path
            if seen[k] then return end
            if b.assets and b.assets[k]~=nil then return end
            seen[k]=true
            queue[#queue+1]={path=path,isClass=isClass==true}
        end
        push("/Game/HLL/Characters/Blueprints_V2/ABP_Rifleman_TPP_V2",true)
        push("/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/TPP_PhysicsAssetV3",false)
        -- Prewarm active-faction role primary weapons & AT launchers FIRST so atomic bot spawn has 0 asset hitch!
        for team=1,2 do
            local fi=effectiveFactionInfo(b,team,map)
            push("/Game/Blueprints/Weapons/WeapBP_V2/"..fi.weapon,true)
            local rTbl=roleWeaponsByMask[fi.mask] or {}
            for _,rList in pairs(rTbl) do
                if rList[1] then push("/Game/Blueprints/Weapons/WeapBP_V2/"..rList[1],true) end
            end
            for _,atW in ipairs(atLauncherByMask[fi.mask] or {}) do
                push("/Game/Blueprints/Weapons/WeapBP_V2/"..atW,true)
            end
        end
        local cw=isCivilWarMatch(b,map)
        for team=1,2 do
            local f=faction(team,map,b)
            local opt=b.opt or {}
            if (opt.UniformMode or 0)==0 then
                for roleId=0,14 do
                    local out=pickUnified(f,roleId,1,opt,team,cw)
                    if out.Uniform then push(out.Uniform[4],false) end
                    if out.Helmet then push(out.Helmet[4],false) end
                end
            else
                for _,r in ipairs(catalog.Uniform) do
                    if (r[2]&f)~=0 then push(r[4],false) end
                end
                for _,r in ipairs(catalog.Helmet) do
                    if (r[2]&f)~=0 then push(r[4],false) end
                end
            end
            for _,r in ipairs(catalog.Head) do
                if (r[2]&f)~=0 then push(r[4],false) end
            end
        end
        for team=1,2 do
            local f=faction(team,map,b)
            for _,wn in ipairs(factionWeapons[f] or {}) do
                push("/Game/Blueprints/Weapons/WeapBP_V2/"..wn,true)
            end
        end
        return queue
    end
    local function meleeWeaponCandidates(fi)
        local code=(fi and fi.code) or "GER"
        if code=="US" then
            return {"Weap_Knife_US_V2","Weap_Feldspaten_GER_V2","Weap_Spade_RUS_V2","Weap_FairbairnSykes"}
        elseif code=="RU" then
            return {"Weap_Spade_RUS_V2","Weap_Feldspaten_GER_V2","Weap_Knife_US_V2","Weap_FairbairnSykes"}
        elseif code=="COM" then
            return {"Weap_FairbairnSykes","Weap_Knife_US_V2","Weap_Feldspaten_GER_V2","Weap_Spade_RUS_V2"}
        end
        return {"Weap_Feldspaten_GER_V2","Weap_Knife_US_V2","Weap_Spade_RUS_V2","Weap_FairbairnSykes"}
    end
    local function isMeleeWeaponKey(k)
        if not k or k=="" then return false end
        local lo=tostring(k):lower()
        return lo:find("knife",1,true)~=nil or lo:find("spade",1,true)~=nil or
               lo:find("feldspaten",1,true)~=nil or lo:find("fairbairn",1,true)~=nil or
               lo:find("shovel",1,true)~=nil or lo:find("melee",1,true)~=nil
    end
    return {
        lookup=lookup,plan=plan,inspect=inspect,apply=apply,collectActivePaths=collectActivePaths,
        isFactionWeapon=isFactionWeapon,isKnownFirearm=isKnownFirearm,
        roleWeaponCandidates=roleWeaponCandidates,atLauncherCandidates=atLauncherCandidates,
        meleeWeaponCandidates=meleeWeaponCandidates,isMeleeWeaponKey=isMeleeWeaponKey,
        effectiveFactionOpt=effectiveFactionOpt
    }
end)()

local function isZombieTeam(b,team)
    local zt=b and b.opt and b.opt.ZombieTeam or 0
    return (zt==1 or zt==2) and (team==zt)
end
local function isTankBattleMode(b)
    return b and b.opt and b.opt.TankBattleMode==1
end

local function setupModel(b,bot,gm,map)
    local p=bot.pawn
    local templateClass=bot.team==1 and gm.AxisPlayerPawnClass or gm.AlliesPlayerPawnClass
    assert(obj(templateClass),"faction pawn class unavailable")
    local src=templateClass:GetCDO()
    local fi=effectiveFactionInfo(b,bot.team,map)
    local roleCands=Looks.roleWeaponCandidates(fi,bot.roleName)
    local rifle=(roleCands and roleCands[1]) or mapWeapon(bot.team,map,b)
    local outfit=Looks.plan(b,bot,map)
    local body,head,hat=outfit.Uniform[4],outfit.Head[4],outfit.Helmet[4]
    bot.checkDress=nil;bot.dressRetries=nil;bot.dressReport=nil;bot.dressProof=nil
    local uniformMesh=ref(b,body)
    local faceMesh=ref(b,head)
    local helmet=ref(b,hat)
    bot.rifle=rifle
    bot.appearance=short(uniformMesh).."/"..short(faceMesh).."/"..short(helmet)
    local function fit(dst,template,asset)
        if not obj(dst) or not obj(template) then return end
        local chosen=kind(asset,"/Script/Engine.SkeletalMesh") and asset or template.SkeletalMesh
        if obj(chosen) and not same(dst.SkeletalMesh,chosen) then dst:SetSkeletalMesh(chosen,true) end
        if obj(template.AnimClass) and not same(dst.AnimClass,template.AnimClass) then dst.AnimClass=template.AnimClass end
        local x=vec(template.RelativeLocation)
        local rot=template.RelativeRotation
        if x and rot then
            dst:K2_SetRelativeLocationAndRotation(x,{Pitch=rot.Pitch,Yaw=rot.Yaw,Roll=rot.Roll},false,{},true)
        end
    end
    fit(p.Mesh,src.Mesh,uniformMesh)
    -- Keep the feet-to-capsule-bottom distance of the faction pawn: ShooterBot's own capsule half-height
    -- can differ from the faction BP, which would make bots hover (or sink) once CharacterMovement walks them.
    read(function()
        local sh=src.CapsuleComponent:GetUnscaledCapsuleHalfHeight()
        local bh=p.CapsuleComponent:GetUnscaledCapsuleHalfHeight()
        local rl=vec(src.Mesh.RelativeLocation)
        local rr=src.Mesh.RelativeRotation
        if type(sh)=="number" and type(bh)=="number" and rl and rr then
            local dz=sh-bh
            if math.abs(dz)>0.5 and math.abs(dz)<80 then
                p.Mesh:K2_SetRelativeLocationAndRotation(v3(rl.X,rl.Y,rl.Z+dz),{Pitch=rr.Pitch,Yaw=rr.Yaw,Roll=rr.Roll},false,{},true)
            end
            once(b,"capsuleFit",("bot capsule fit srcHH=%.1f botHH=%.1f meshZ=%.1f adjust=%.1f"):format(sh,bh,rl.Z,dz))
        end
    end)
    fit(p.HeadMesh,src.HeadMesh,faceMesh)
    fit(p.Mesh_1P,src.Mesh_1P)
    if obj(p.Helmet) then
        local targetHat=kind(helmet,"/Script/Engine.StaticMesh") and helmet
            or (obj(src.Helmet) and obj(src.Helmet.StaticMesh) and src.Helmet.StaticMesh or nil)
        if obj(targetHat) and not same(p.Helmet.StaticMesh,targetHat) then p.Helmet:SetStaticMesh(targetHat) end
    end
    if obj(p.Mesh) then
        if not obj(p.Mesh.AnimClass) then
            local a=ref(b,"/Game/HLL/Characters/Blueprints_V2/ABP_Rifleman_TPP_V2",true)
            if obj(a) then p.Mesh.AnimClass=a end
        end
        local phys=read(function()return p.Mesh.PhysicsAssetOverride end)
            or read(function()return p.Mesh.SkeletalMesh.PhysicsAsset end)
        if not obj(phys) then
            phys=ref(b,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/TPP_PhysicsAssetV3")
            if kind(phys,"/Script/Engine.PhysicsAsset") then read(function()p.Mesh:SetPhysicsAsset(phys,true)end) end
        end
    end
    if obj(src.StandingPoseMesh) then p.StandingPoseMesh=src.StandingPoseMesh end
    if obj(src.CrouchPoseMesh) then p.CrouchPoseMesh=src.CrouchPoseMesh end
    if obj(src.PronePoseMesh) then p.PronePoseMesh=src.PronePoseMesh end
    -- Friendly overhead markers: enable ONLY for friendly infantry (bot.team == b.side).
    -- Explicitly disable on enemy bots and tank crew to cut active Slate overhead widgets by ~75%!
    local wantIndicators=(bot.team==b.side) and not bot.isTankCrew and bot.roleId~=11 and bot.roleId~=12
    for _,nm in ipairs({"PlayerIndicator","MedicIndicator","CriticalIndicator"}) do
        read(function()
            local sc,dc=src[nm],p[nm]
            if obj(sc) and obj(dc) then
                if wantIndicators then
                    local cls=sc.IndicatorClass
                    if obj(cls) then dc.IndicatorClass=cls end
                    dc.bAutoCreate=sc.bAutoCreate
                    dc.bWantsIndicator=sc.bWantsIndicator
                else
                    dc.bAutoCreate=false
                    dc.bWantsIndicator=false
                end
            end
        end)
    end
    if wantIndicators then
        once(b,"indicatorFit",("bot overhead indicator class=%s auto=%s wants=%s"):format(
            short(read(function() return p.PlayerIndicator.IndicatorClass end)),
            tostring(read(function() return p.PlayerIndicator.bAutoCreate end)),
            tostring(read(function() return p.PlayerIndicator.bWantsIndicator end))))
    end
    -- Copy FallDamageCurve & suppression curves from faction pawn CDO so AShooterBot never crashes on landing
    read(function() if obj(src.FallDamageCurve) then p.FallDamageCurve=src.FallDamageCurve end end)
    read(function() if obj(src.Suppression_SoundCurve) then p.Suppression_SoundCurve=src.Suppression_SoundCurve end end)
    read(function() if obj(src.Suppression_ShakeCurve_Firearm) then p.Suppression_ShakeCurve_Firearm=src.Suppression_ShakeCurve_Firearm end end)
    read(function() if obj(src.Suppression_ShakeCurve_Explosion) then p.Suppression_ShakeCurve_Explosion=src.Suppression_ShakeCurve_Explosion end end)
    p.HelmetAttachSocketName=src.HelmetAttachSocketName
    p.m_BackupTeam=bot.team
    -- Match combat replication distance (400m) & sane 15Hz/4Hz update rate so 100 bots never
    -- saturate ListenServer/Client bandwidth while staying buttery smooth on LAN & CloudHub relay!
    pcall(function()
        local srcCull=read(function() return src.NetCullDistanceSquared end,0) or 0
        local wantCull=math.max(math.min(srcCull,2500000000.0),1600000000.0) -- >= 400m^2
        if (read(function() return p.NetCullDistanceSquared end,0) or 0)<wantCull then
            p.NetCullDistanceSquared=wantCull
        end
        p.NetUpdateFrequency=15.0
        p.MinNetUpdateFrequency=4.0
        p.NetPriority=1.5
    end)
    -- Decouple ControlRotation (head/rifle AimOffset) from ActorRotation (pelvis/legs) and copy vanilla CMC locomotion tuning!
    p.bUseControllerRotationYaw=false
    read(function()
        local sm,dm=src:GetMovementComponent(),p:GetMovementComponent()
        if obj(sm) and obj(dm) then
            for _,k in ipairs({"MaxWalkSpeed","MaxWalkSpeedCrouched","MaxAcceleration","BrakingDecelerationWalking",
                "GroundFriction","BrakingFrictionFactor","BrakingFriction","bUseSeparateBrakingFriction",
                "MaxStepHeight","WalkableFloorAngle"}) do
                local v=read(function() return sm[k] end)
                if v~=nil then pcall(function() dm[k]=v end) end
            end
            local rr=read(function() return sm.RotationRate end)
            if rr then pcall(function() dm.RotationRate={Pitch=rr.Pitch,Yaw=rr.Yaw,Roll=rr.Roll} end) end
            pcall(function() dm.bOrientRotationToMovement=false; dm.bUseControllerDesiredRotation=false end)
        end
    end)
end
local function showModel(bot)
    local p=bot.pawn
    assert(kind(p,"/Script/HLL.ShooterBot") and obj(p.Mesh.SkeletalMesh),"no infantry model")
    p:SetActorHiddenInGame(false)
    p:SetActorEnableCollision(true)
    p:SetActorTickEnabled(true)
    local move=p:GetMovementComponent()
    if obj(move) then
        if not move:IsActive() then move:Activate(true) end
        if not move:IsComponentTickEnabled() then move:SetComponentTickEnabled(true) end
        if not obj(move.UpdatedComponent) and obj(p.CapsuleComponent) then move:SetUpdatedComponent(p.CapsuleComponent) end
        move.bRunPhysicsWithNoController=true
        pcall(function() move.bOrientRotationToMovement=false; move.bUseControllerDesiredRotation=false end)
        if move.MovementMode==0 then move:SetMovementMode(1,0) end -- Native MOVE_Walking!
        if move.MaxWalkSpeed<100 then move.MaxWalkSpeed=440 end
        if move.MaxAcceleration<100 then move.MaxAcceleration=1800 end
    end
    p:SetMovementBlockedByAnimation(false)
    p.Mesh:SetHiddenInGame(false,false);p.Mesh:SetVisibility(true,false)
    for _,part in ipairs({p.Mesh,p.HeadMesh,p.Helmet}) do
        if obj(part) then part:SetOnlyOwnerSee(false);part:SetOwnerNoSee(false) end
    end
    if not obj(p.Mesh:GetAnimInstance()) and obj(p.Mesh.AnimClass) then p.Mesh:SetAnimationMode(0) end
    if obj(p.HeadMesh) then p.HeadMesh:SetHiddenInGame(false,false);p.HeadMesh:SetVisibility(true,false) end
    if obj(p.Helmet) then p.Helmet:SetHiddenInGame(false,false);p.Helmet:SetVisibility(true,false) end
    if obj(p.Mesh_1P) then p.Mesh_1P:SetHiddenInGame(true,false) end
end
local function _clearAutonomousTick(m)
    if m.bOnlyAllowAutonomousTickPose==true then m.bOnlyAllowAutonomousTickPose=false end
end
local function _setTickIntervalZero(m) m:SetComponentTickInterval(0) end
-- Use reflected mesh properties as well as the native near/far policy. A
-- uniform swap can reset component ticking without replacing the pawn.
-- Apply VisibilityBasedAnimTickOption/TickInterval defaults ONLY once at spawn (init=true);
-- ongoing dynamic distance/visibility LOD is managed cleanly by C++ HLLAI SignificanceManager.
local function refreshBotMesh(m,init)
    if not obj(m) then return end
    if not m:IsComponentTickEnabled() then m:SetComponentTickEnabled(true) end
    if m.bPauseAnims then m.bPauseAnims=false end
    if m.bNoSkeletonUpdate then m.bNoSkeletonUpdate=false end
    if m.bEnableUpdateRateOptimizations then m.bEnableUpdateRateOptimizations=false end
    pcall(_clearAutonomousTick,m)
    if m.GlobalAnimRateScale==0 then m.GlobalAnimRateScale=1 end
    if init then
        if m.VisibilityBasedAnimTickOption~=0 then m.VisibilityBasedAnimTickOption=0 end
        pcall(_setTickIntervalZero,m)
    end
end
local function extractWeaponKey(w)
    if not obj(w) then return "" end
    local s=short(w)
    return s:match("^(Weap_.-)_C_%d+$") or s:match("^(Weap_.-)_C$") or s
end
local function spawnRoleWeaponForBot(b,bot,g,gm,pose,p,cands)
    for _,wn in ipairs(cands or {}) do
        local cls=ref(b,"/Game/Blueprints/Weapons/WeapBP_V2/"..wn,true)
        if not obj(cls) and not wn:find("/",1,true) then
            cls=ref(b,"/Game/Blueprints/Weapons/WeapBP_V2/Update_21/"..wn,true)
        end
        if obj(cls) then
            local r=create(g,gm,cls,pose,p)
            if obj(r) and kind(r,"/Script/HLL.ShooterWeapon") and same(r:GetOwner(),p) then
                finish(g,r,pose)
                if not same(r.MyPawn,p) then
                    r.MyPawn=p
                    r:OnRep_MyPawn()
                end
                pcall(function()
                    if (r.CurrentAmmoInfo.CurrentAmmo or 0)<2 then r.CurrentAmmoInfo.CurrentAmmo=6 end
                    if (r.CurrentClipInfo.CurrentAmmoInWeapon or 0)<1 then
                        local mx=read(function() return r.CurrentClipInfo.MaxAmmoInClip end,0) or 0
                        r.CurrentClipInfo.CurrentAmmoInWeapon=(mx>0) and mx or 8
                    end
                    r.CurrentClipInfo.bChambered=true
                end)
                return r,(wn:match("([^/]+)$") or wn)
            elseif obj(r) then
                pcall(function() r:K2_DestroyActor() end)
            end
        end
    end
    return nil,nil
end
local function equip(b,bot,g,gm,pose)
    assert(myBody(bot),"missing NPC controller")
    local p=bot.pawn
    local fi,facOverridden=effectiveFactionInfo(b,bot.team,b.map)
    local inv=p.Inventory
    local count=nitems(inv,128)
    local index1=b.primary+1
    assert(index1>=1 and index1<=32,"unknown primary slot")

    -- Zombie Mod: zombie team bots ONLY carry and equip their faction melee weapon (strip ALL firearms/grenades/AT!)
    if isZombieTeam(b,bot.team) then
        local meleeW=nil
        local meleeKey=nil
        for i=1,count do
            local iw=inv[i]
            if obj(iw) and kind(iw,"/Script/HLL.ShooterWeapon") then
                local ik=extractWeaponKey(iw)
                if Looks.isMeleeWeaponKey(ik) then
                    meleeW=iw; meleeKey=ik; break
                end
            end
        end
        if not obj(meleeW) then
            meleeW,meleeKey=spawnRoleWeaponForBot(b,bot,g,gm,pose,p,Looks.meleeWeaponCandidates(fi))
        end
        if obj(meleeW) then
            local stripped=0
            for i=1,count do
                local iw=inv[i]
                if obj(iw) and not same(iw,meleeW) then
                    inv[i]=nil
                    pcall(function() iw:SetActorHiddenInGame(true); iw:K2_DestroyActor() end)
                    stripped=stripped+1
                end
            end
            for n=count+1,index1-1 do inv[n]=nil end
            inv[index1]=meleeW
            if index1>count then count=index1 end
            for i=1,count do
                if i~=index1 and obj(inv[i]) and same(inv[i],meleeW) then inv[i]=nil end
            end
            bot.spawnedGun=meleeW
            bot.rifle=meleeKey or "Weap_Feldspaten_GER_V2"
            p:EquipSlot(b.primary,false,false)
            if not obj(p.CurrentWeapon) or not same(p.CurrentWeapon,meleeW) then
                p.CurrentWeapon=meleeW
                p:OnRep_CurrentWeapon(nil)
            end
            pcall(weaponAudio,meleeW,"ai-zombie-"..tostring(bot.num or 0),true)
            local zLogK="zombieEquipLog_"..tostring(bot.team)
            if not b[zLogK] then
                b[zLogK]=true
                botFixLog(("[ZOMBIE-EQUIP] team=%d faction=%s melee=%s stripped=%d"):format(
                    bot.team,tostring(fi.name),tostring(meleeKey),stripped))
            end
            return meleeW
        end
    end

    local w=p.CurrentWeapon
    if not kind(w,"/Script/HLL.ShooterWeapon") and count>=index1 then
        w=inv[index1]
    end
    local needReplace=false
    local oldKey=""
    local modCands=(ModHost and ModHost.active) and ModHost.getRoleWeapons(bot.team,bot.roleName) or nil
    if kind(w,"/Script/HLL.ShooterWeapon") then
        oldKey=extractWeaponKey(w)
        if modCands and #modCands>0 then
            local matchedMod=false
            local okLow=oldKey:lower()
            for _,mc in ipairs(modCands) do
                local leaf=(mc:match("([^/]+)$") or mc):lower()
                if okLow==leaf then matchedMod=true; break end
            end
            if not matchedMod then needReplace=true end
        elseif facOverridden then
            if Looks.isFactionWeapon(oldKey,fi.mask,bot.roleName,true) then
                local logK="facNativeWeapLog_"..tostring(bot.team).."_"..tostring(fi.name)
                if not b[logK] then
                    b[logK]=true
                    botFixLog(("CustomFaction native inventory verified team=%d faction=%s role=%s weapon=%s"):format(
                        bot.team,tostring(fi.name),tostring(bot.roleName),oldKey))
                end
            else
                needReplace=true
            end
        end
    end
    if not kind(w,"/Script/HLL.ShooterWeapon") or needReplace then
        local cands={}
        if modCands and #modCands>0 then
            for _,wn in ipairs(modCands) do cands[#cands+1]=wn end
        end
        for _,wn in ipairs(Looks.roleWeaponCandidates(fi,bot.roleName) or {}) do cands[#cands+1]=wn end
        if bot.rifle and bot.rifle~="" then cands[#cands+1]=bot.rifle end
        local newW,newKey=spawnRoleWeaponForBot(b,bot,g,gm,pose,p,cands)
        if obj(newW) then
            local oldW=needReplace and w or nil
            bot.spawnedGun=newW
            bot.rifle=newKey or bot.rifle
            for n=count+1,index1-1 do inv[n]=nil end
            inv[index1]=newW
            if index1>count then count=index1 end
            assert(same(inv[index1],newW),"rifle not in primary slot")
            p:EquipSlot(b.primary,false,false)
            if not obj(p.CurrentWeapon) or not same(p.CurrentWeapon,newW) then
                p.CurrentWeapon=newW
                p:OnRep_CurrentWeapon(nil)
            end
            if obj(oldW) and not same(oldW,newW) then
                for i=1,count do
                    if obj(inv[i]) and same(inv[i],oldW) and i~=index1 then inv[i]=nil end
                end
                pcall(function() oldW:SetActorHiddenInGame(true); oldW:K2_DestroyActor() end)
            end
            if needReplace then
                local repK="facRepWeapLog_"..tostring(bot.team).."_"..tostring(bot.roleName)
                if not b[repK] then
                    b[repK]=true
                    botFixLog(("CustomFaction weapon replaced team=%d faction=%s role=%s old=%s -> new=%s"):format(
                        bot.team,tostring(fi.name),tostring(bot.roleName),oldKey,tostring(newKey)))
                end
            end
            w=newW
        elseif not kind(w,"/Script/HLL.ShooterWeapon") then
            error("rifle class missing "..tostring(bot.rifle))
        end
    elseif not obj(p.CurrentWeapon) then
        assert(same(w.MyPawn,p),"foreign weapon")
        p:EquipSlot(b.primary,false,false)
        if not obj(p.CurrentWeapon) then
            p.CurrentWeapon=w
            p:OnRep_CurrentWeapon(nil)
        end
    end
    -- When custom faction is active, scrub any wrong-faction secondary firearms/AT launchers from Inventory
    -- and ensure AntiTank bots carry their target custom faction's rocket launcher on the same tick!
    if facOverridden or (ModHost and ModHost.active) then
        local modActive = (ModHost and ModHost.active) and true or false
        local freedAtSlot=nil
        local hasTargetAt=false
        local curCount=nitems(inv,32)
        for i=1,curCount do
            local iw=inv[i]
            if i~=index1 and obj(iw) and kind(iw,"/Script/HLL.ShooterWeapon") then
                local ik=extractWeaponKey(iw)
                if modActive and isRocketLauncherName(ik) then
                    inv[i]=nil
                    pcall(function() iw:SetActorHiddenInGame(true); iw:K2_DestroyActor() end)
                elseif facOverridden and Looks.isKnownFirearm(ik) then
                    if Looks.isFactionWeapon(ik,fi.mask,bot.roleName,false) then
                        if isRocketLauncherName(ik) then hasTargetAt=true end
                    else
                        if isRocketLauncherName(ik) or isAtRifleName(ik) then freedAtSlot=freedAtSlot or i end
                        inv[i]=nil
                        pcall(function() iw:SetActorHiddenInGame(true); iw:K2_DestroyActor() end)
                    end
                end
            end
        end
        if bot.roleName=="AntiTank" and not hasTargetAt and not (ModHost and ModHost.active) and not (b.opt and b.opt.ForbidAiAtWeapons==1) and (needReplace or freedAtSlot) then
            local atW,atKey=spawnRoleWeaponForBot(b,bot,g,gm,pose,p,Looks.atLauncherCandidates(fi))
            if obj(atW) then
                local targetSlot=freedAtSlot
                if not targetSlot then
                    for s=index1+1,8 do
                        if s>curCount or not obj(inv[s]) then targetSlot=s; break end
                    end
                end
                if targetSlot then
                    for pad=curCount+1,targetSlot-1 do inv[pad]=nil end
                    inv[targetSlot]=atW
                    pcall(weaponAudio,atW,"ai-at-"..bot.num,true)
                    local atLogK="facAtRepLog_"..tostring(bot.team).."_"..tostring(fi.name)
                    if not b[atLogK] then
                        b[atLogK]=true
                        botFixLog(("CustomFaction AT launcher equipped team=%d faction=%s slot=%d weapon=%s"):format(
                            bot.team,tostring(fi.name),targetSlot-1,tostring(atKey)))
                    end
                else
                    pcall(function() atW:K2_DestroyActor() end)
                end
            end
        end
    end
    w=p.CurrentWeapon
    assert(kind(w,"/Script/HLL.ShooterWeapon") and same(w.MyPawn,p),"NPC could not equip")
    bot.weapon=w
    -- The controller usually equips the role's native weapon before the
    -- fallback rifle is considered. The two can have unrelated skeletons.
    bot.weaponKey=extractWeaponKey(w)
    if bot.weaponKey=="" then bot.weaponKey=bot.rifle end
    bot.braced=bot.weaponKey=="Weap_M1919_V2" or bot.weaponKey=="Weap_MG34_V2" or bot.weaponKey=="Weap_MG42_V2"
        or bot.weaponKey=="Weap_LewisGun" or bot.weaponKey=="Weap_DP-27"
    bot.gunIdentity=id(w)
    if ModHost and ModHost.active then
        pcall(ModHost.styleWeapon,b.state,w,bot.weaponKey,bot.team)
    end
    weaponAudio(w,"ai-"..bot.num,true)
    -- Bind 3P Rifle/SMG/MG WeaponTPPAnimationSet & disable URO so Walk/Jog/Sprint legs animate immediately!
    pcall(function()
        local m=p.Mesh
        if obj(m) then
            pcall(refreshBotMesh,m,true)
            pcall(refreshBotMesh,p.HeadMesh,true)
            local anim=m:GetAnimInstance()
            if obj(anim) then
                local native=read(function() return w:GetTPPAnimationSet() end)
                local selected=read(function() return anim.AnimSet end)
                if kind(native,"/Script/HLL.WeaponTPPAnimationSet") and not same(native,selected) then
                    pcall(function() anim.AnimSet=native end)
                end
            end
        end
        local gm3=w.Mesh3P
        if obj(gm3) then
            pcall(refreshBotMesh,gm3,true)
            if not obj(gm3:GetAnimInstance()) then
                local srcGun=read(function() return w:GetClass():GetCDO().Mesh3P end)
                if obj(srcGun) and obj(srcGun.AnimClass) then
                    gm3.AnimClass=srcGun.AnimClass
                    gm3:SetAnimationMode(0)
                end
            end
        end
    end)
end
local function getSharedBlackboardData(b,fallbackOuter)
    if b and obj(b.sharedBBData) and b.sharedEnemyKey then
        return b.sharedBBData,b.sharedEnemyKey
    end
    local outer=(b and obj(b.gm)) and b.gm or fallbackOuter
    if not obj(outer) then return nil end
    local data=StaticConstructObject(StaticFindObject("/Script/AIModule.BlackboardData"),outer)
    if not obj(data) then return nil end
    local key=StaticConstructObject(StaticFindObject("/Script/AIModule.BlackboardKeyType_Object"),data)
    if not obj(key) then return nil end
    local name=FName("Enemy",1)
    local keys=data.Keys
    if nitems(keys,16)>0 and str(keys[1].EntryName)~="Enemy" then return nil end
    keys[1]={EntryName=name,KeyType=key,bInstanceSynced=false}
    if keys:GetArrayNum()~=1 or str(keys[1].EntryName)~="Enemy" or not obj(keys[1].KeyType) then return nil end
    if b then b.sharedBBData=data; b.sharedEnemyKey=name end
    return data,name
end
local function board(b,bot)
    local ai=bot.ai
    if bot.black and obj(bot.black) and same(ai.BlackboardComp,bot.black) then return true end
    if not controlled(bot) or not obj(ai.BlackboardComp) then return false end
    -- Reuse ONE shared BlackboardData UObject across all bots instead of StaticConstructObject x2 per bot!
    local data,name=getSharedBlackboardData(b,ai)
    if not obj(data) or not name then return false end
    if not ai:UseBlackboard(data,{}) then return false end
    local bb=ai.BlackboardComp
    if not obj(bb) then return false end
    bb:SetValueAsObject(name,bot.pawn)
    local worked=same(bb:GetValueAsObject(name),bot.pawn)
    bb:ClearValue(name)
    if not worked then return false end
    bot.black=bb;bot.enemyKey=name
    return true
end
local function birth(b,bot,x,g,gm,st,spot,now)
    enforceMgCap(b,bot)
    officer(b,bot,g,gm,st,spot.pose)
    bot.stage="body"
    local cls=obj(b.clsBot) and b.clsBot or findClass("/Script/HLL.ShooterBot")
    if obj(cls) then b.clsBot=cls end
    local p=create(g,gm,cls,spot.pose,nil,1)
    if not p then bot.nextLife=now+2;return false end
    assert(kind(p,"/Script/HLL.ShooterBot"),"not a ShooterBot")
    bot.pawn=p;bot.body=id(p)
    p.AutoPossessAI=0;p.AutoPossessPlayer=0;p.AutoReceiveInput=0
    -- Keep pawn hidden across finish() + Possess() + Looks.apply() + equip() so ZERO frames ever render
    -- with the map's old native faction uniform or weapon!
    pcall(function()
        p:SetActorHiddenInGame(true)
        if obj(p.Mesh) then p.Mesh:SetHiddenInGame(true,false) end
        if obj(p.HeadMesh) then p.HeadMesh:SetHiddenInGame(true,false) end
        if obj(p.Helmet) then p.Helmet:SetHiddenInGame(true,false) end
    end)
    bot.stage="uniform"
    if b.births<2 then note(bot.tag.." body initialized "..short(p)) end
    setupModel(b,bot,gm,x.active)
    bot.stage="finish"
    finish(g,p,spot.pose)
    pcall(function() p:SetActorHiddenInGame(true) end)
    assert(usableActor(b,p) and usableActor(b,bot.ai),"invalid after finish")
    assert(not obj(p:GetController()) and controlled(bot) and not obj(bot.ai:K2_GetPawn()),"busy pawn")
    bot.stage="control"
    bot.ai:Possess(p)
    assert(myBody(bot) and same(p.PlayerState,bot.ps) and bot.ps.bIsABot,"AI possession not acknowledged")
    bot.ps.PlayingState=2;bot.ps.LastPawnRestartTime=now
    local position=loc(p)
    assert(position and dist(position,spot.hq.at)<(spot.near and 17000 or 1050),"bad spawn placement")
    bot.stage="appearance"
    -- Apply target custom faction uniform + helmet + head IMMEDIATELY after Possess() while STILL hidden!
    if bot.outfit then pcall(Looks.apply,p,bot.outfit,b,false,true,false) end
    bot.checkDress=now+0.15+(bot.num%8)*.03
    bot.stage="rifle"
    -- Validate / replace weapon against effective custom faction on the SAME tick while STILL hidden!
    equip(b,bot,g,gm,spot.pose)
    -- Re-verify uniform/helmet/head if Possess/equip touched any component, then unhide atomically!
    if bot.outfit then pcall(Looks.apply,p,bot.outfit,b,false,true,false) end
    if ModHost and ModHost.active then pcall(ModHost.stylePawn,b.state,p,bot.team) end
    showModel(bot)
    bot.stage="blackboard"
    local ok,res=pcall(board,b,bot)
    if not ok or not res then
        once(b,"noBB","Enemy key unavailable: "..tostring(res):sub(1,240))
    end
    bot.stage="roster"
    if bot.botRow and bot.botRow<=nitems(st.Bots) and not index(st.Bots,p) then
        local old=id(st.Bots[bot.botRow])
        if not old or old==bot.deadBody then st.Bots[bot.botRow]=p end
    end
    bot.deadBody=nil
    bot.botRow=register(st.Bots,p)
    bot.deployed=markDeployed(gm,bot,true)
    bot.life=bot.life+1;bot.alive=true;bot.born=now;bot.phase="active"
    bot.farMarkerHidden=nil
    bot.strideProbe=nil;bot.nextStride=now+.65+(bot.num%8)*.09
    bot.meshChecked=obj(p.Mesh) and id(p.Mesh.SkeletalMesh) or nil;bot.animSetChecked=true;bot.poseDue=now+.2
    bot.prevPos=position;bot.pos=position;bot.due=now+.45
    bot.unitDue=bot.member and (now+15+(bot.num%7)*.25) or (now+.35)
    bot.redeployAt=now+14
    openLife(b,bot)
    bot.stage="live";bot.blackReady=ok and res==true
    b.births=b.births+1
    if bot.team==b.side then b.friendlyBirths=(b.friendlyBirths or 0)+1 end
    note(("%s life=%d spawn=%s offset=%.1fm pawn=%s mesh=%s anim=%s rifle=%s deployed=%d"):format(
        bot.tag,bot.life,short(spot.hq.actor),dist(position,spot.hq.at)/100,short(p),short(p.Mesh.SkeletalMesh),
        short(p.Mesh:GetAnimInstance()),short(bot.weapon),bot.deployed))
    return true
end

Posts=(function()
    local function living(s)
        return s.alive and s.pos and myBody(s)
    end
    local function clearArea(b,t,p,gap,manual)
        if not manual and b.here and dist(p,b.here)<(t==b.humanSide and 260 or gap) then return false end
        for _,q in ipairs(b.slots) do
            if q.alive and q.pos and dist(p,q.pos)<(q.team==t and 240 or gap) then return false end
        end
        return true
    end
    -- Traces can return weak actor/component handles rather than UObjects.
    local function resolve(z)
        if not z then return end
        local value=read(function()return z:Get()end)
        if obj(value) then return value end
        if obj(z) then return z end
    end
    local function floorAt(b,s,p)
        local hit={}
        b.queries=b.queries+1
        if not b.sys:LineTraceSingle(s.pawn,step(p,0,0,75),step(p,0,0,-195),b.traceChannel or 0,false,{},0,hit,true,clearColor,clearColor,0) then return end
        local pos=vec(hit.ImpactPoint) or vec(hit.Location)
        local normal=vec(hit.ImpactNormal)
        if not pos or not normal or normal.Z<.84 or dist(p,pos)>8 or math.abs(pos.Z+99-p.Z)>65 then return end
        local part=resolve(hit.Component)
        local actor=resolve(hit.Actor) or (part and read(function()return part:GetOwner()end))
        local bad=isBadOrRoofSurface(b,s.pawn,pos,actor,part,false)
        if bad then return end
        return pos
    end
    local function room(b,s,p,r)
        local a=step(p,0,0,r+32)
        b.queries=b.queries+1
        return b.sys:CapsuleTraceSingle(s.pawn,a,step(a,0,0,82),r,r+3,b.traceChannel or 0,false,{},0,{},true,clearColor,clearColor,0)==false
    end
    local function site(b,s,c,goal,op,relaxed)
        if not clearArea(b,s.team,c,s.manual and 900 or op and 2400 or 4500,s.manual) then return nil,"enemy" end
        local selfKey=op and (s.team..":"..s.unit) or nil
        local isAiOp=(op and not s.manual)
        local opGap=relaxed and 5500 or 6500
        local grGap=3500
        for rk,row in pairs(b.posts) do
            if rk~=selfKey and row and row.at then
                local minGap
                if isAiOp then
                    if row.team==s.team then
                        minGap=row.op and opGap or grGap
                    else
                        minGap=1600
                    end
                else
                    minGap=(not op and not row.op) and 20000 or 1600
                end
                if dist(c,row.at)<minGap then return nil,"spacing" end
            end
        end
        if isAiOp then
            for _,sr in pairs(b.sysGRs or {}) do
                if sr and not sr.dismantled and sr.team==s.team and sr.at and dist(c,sr.at)<grGap then
                    return nil,"spacing"
                end
            end
        end
        local sp=b.state.RegisteredSpawns
        for i=1,nitems(sp,512) do
            local a=sp[i]
            if liveObj(b,a) then
                local at=loc(a)
                local oldOwn=selfKey and b.posts[selfKey] and same(a,b.posts[selfKey].actor)
                if not oldOwn and at then
                    local minGap
                    if isAiOp then
                        local aTeam=read(function() return a.m_OwningTeam end,0)
                        if aTeam==s.team then
                            if kind(a,"/Script/HLL.Outpost") then minGap=opGap
                            elseif kind(a,"/Script/HLL.Garrison") then minGap=grGap
                            else minGap=1500 end
                        else
                            minGap=1500
                        end
                    else
                        minGap=(not op and kind(a,"/Script/HLL.Garrison")) and 20000 or 1500
                    end
                    if dist(c,at)<minGap then return nil,"spacing" end
                end
            end
        end
        local p=floorAt(b,s,c)
        local radius=op and 76 or 144
        if not p or not room(b,s,p,radius) then return nil,"floor/room" end
        -- Fast 4-point footprint & exit check (cuts trace cost by >60% and succeeds reliably on natural terrain).
        local exits=0
        for i=0,3 do
            local angle=i*math.pi/2
            local x,y=math.cos(angle),math.sin(angle)
            local f=floorAt(b,s,step(c,x*radius,y*radius))
            if not f or math.abs(p.Z-f.Z)>42 then return nil,"slope" end
            local e=floorAt(b,s,step(c,x*295,y*295))
            if e and math.abs(e.Z-p.Z)<52 and room(b,s,e,44) then exits=exits+1 end
        end
        if exits<1 then return nil,"exit" end
        return p
    end
    local function prefix(b,s)
        return effectiveFactionInfo(b,s.team,b.map).prefix
    end
    local function destroy(r)
        if obj(r.actor) and id(r.actor)==r.key then read(function()r.actor:K2_DestroyActor()end) end
    end
    local function build(b,s,p,op,k,now)
        local typ=op and "Outpost" or "Garrison"
        local faction=prefix(b,s)
        if s.manual then
            local w=short(s.pawn.CurrentWeapon):upper()
            for _,army in ipairs({"GER","US","RU","COM","CAN"}) do
                if w:find("_"..army.."_",1,true) or w:find("_"..army.."$",1,false) then faction=army;break end
            end
        end
        local name=faction.."_"..typ
        local cls=ref(b,"/Game/Blueprints/Spawns/"..name,true)
        if not obj(cls) then once(b,name,"unavailable post "..name);return end
        local platoon=s.ps:GetPlatoon()
        if not s.manual and (not obj(platoon) or not same(platoon.Officer,s.ps) or platoon.Team~=s.team) then return end
        local pose=trans(p,bearing(s.targetAt,p))
        local a=create(b.game,b.gm,cls,pose,s.pawn,2)
        if not obj(a) then return end
        local oldPost=b.posts[k]
        local r={actor=a,key=id(a),op=op,team=s.team,unit=s.unit,flag=s.flag,goal=s.targetAt,at=p,born=now,role=s.role,manual=s.manual==true}
        local ok,err=pcall(function()
            assert(kind(a,"/Script/HLL."..typ),"unexpected spawn type")
            a.m_OwningTeam=s.team
            a.WaveIntervalSeconds=2.0
            if op then
                local flag=pcall(function() a.m_OwningPlatoon=platoon end)
                r.bound=flag and read(function()return same(a.m_OwningPlatoon,platoon)end,false)
            end
            finish(b.game,a,pose)
            a.m_OwningTeam=s.team
            a.WaveIntervalSeconds=2.0
            if op then pcall(function() a.m_OwningPlatoon=platoon end) end
            local at=loc(a)
            assert(at and dist(at,p)<240 and math.abs(at.Z-p.Z)<140 and a.m_OwningTeam==s.team,"invalid finished placement")
            assert(same(a:GetWorld(),b.state:GetWorld()),"changed world")
            if op then
                r.bound=same(a.m_OwningPlatoon,platoon)
                assert(r.bound,"outpost not assigned to officer's platoon")
            end
            r.at=at
        end)
        if not ok then destroy(r);once(b,"post:"..name,name.." rejected "..tostring(err):sub(-100));return end
        if oldPost and oldPost.key~=r.key then destroy(oldPost) end
        b.posts[k]=r
        b.cooldowns[k]=now+(op and 40 or 95)
        note(("%s post=%s flag=%s distance=%.1fm registered=%s platoon=%s"):format(s.tag,name,s.flag,
            dist(r.at,s.targetAt)/100,tostring(index(b.state.RegisteredSpawns,a)~=nil),tostring(r.bound)))
    end
    local function spawn(b,bot,now)
        if not b.posts or bot.life<1 then return end
        for _,k in ipairs({bot.team..":"..bot.unit,tostring(bot.team)}) do
            local r=b.posts[k]
            if r and r.team==bot.team and (not r.op or r.unit==bot.unit)
                and now>=r.born+6 and obj(r.actor) and id(r.actor)==r.key
                and r.actor.m_OwningTeam==bot.team and not r.actor:IsSpawningBlocked()
                and (b.clogged and b.clogged[r.key] or 0)<now and clearArea(b,bot.team,r.at,3200) then
                return r
            end
        end
    end
    local function restoreCosts(b)
        for _,row in pairs(b.freeItems or {}) do
            read(function()
                if obj(row.a) and id(row.a)==row.key then
                    row.a[row.field]=row.old
                end
            end)
        end
        b.freeItems=nil;b.costAt=nil;b.upgradeScanAt=nil;b.dispenserScanAt=nil
    end
    local function zeroField(b,a,field,targetVal)
        local old=read(function()return a[field]end)
        if old==nil or old==targetVal then return end
        if type(targetVal)=="number" and (type(old)~="number" or old<=0 or old>100000) then return end
        if type(targetVal)=="boolean" and type(old)~="boolean" then return end
        local token=id(a)
        if not token then return end
        local k=token.."."..field
        b.freeItems=b.freeItems or {}
        if not b.freeItems[k] then b.freeItems[k]={key=token,a=a,old=old,field=field} end
        read(function()
            a[field]=targetVal
            if a[field]==targetVal then
                once(b,"free:"..k,"zero-supply "..short(a).."."..field.." "..tostring(old).."->"..tostring(targetVal))
            end
        end)
    end
    local function zeroDispenserItem(b,a)
        if not obj(a) then return end
        -- If a is a UClass (e.g. TSubclassOf<AHLLDispenserItem> inside w.DispenseItems), resolve its CDO!
        local cdo=read(function()return a:GetCDO()end)
            or read(function()return a:GetClassDefaultObject()end)
            or read(function()return a.ClassDefaultObject end)
        if obj(cdo) and not same(cdo,a) then a=cdo end
        if not (kind(a,"/Script/HLL.HLLDispenserItem_StructureBase") or kind(a,"/Script/HLL.HLLDispenserItem") or kind(a,"/Script/HLL.HLLDispenserItem_Garrison")) then return end
        zeroField(b,a,"SuppliesCost",0)
        zeroField(b,a,"NonFriendlySectorSuppliesCost",0)
        zeroField(b,a,"bDifferentCostInNonFriendlySector",false)
    end
    local function zeroUpgrade(b,u)
        if not obj(u) then return end
        zeroField(b,u,"SuppliesCost",0)
    end
    local function zeroConstructCosts(b,now)
        -- When native HLLBotFix C++ hooks are active, C++ owns InstantFreeBuild CDO caching & live toggle-off restoration;
        -- in Lua-only fallback mode, respect InstantFreeBuild==0 and restore cached costs cleanly.
        if b.nativeFix or (b.opt and b.opt.InstantFreeBuild==0) then
            if b.freeItems then restoreCosts(b) end
            return
        end
        if not obj(b.hero) then return end
        if now<(b.costAt or 0) then return end
        b.costAt=now+.24
        -- 1. Active Watch / Wrench / Hammer held by local player
        local w=b.hero and b.hero.CurrentWeapon
        if obj(w) then
            if kind(w,"/Script/HLL.ShooterWeapon_Dispenser") or short(w):lower():find("watch",1,true) or short(w):lower():find("wrench",1,true) then
                read(function()
                    local items=w.DispenseItems
                    for i=1,nitems(items,99) do
                        local entry=items[i]
                        if obj(entry) then zeroDispenserItem(b,entry)
                        else
                            for _,key in ipairs({"Item","DispenseItem","DispenserItem","ItemInstance","Ghost"}) do
                                read(function()zeroDispenserItem(b,entry[key])end)
                            end
                        end
                    end
                end)
                for _,key in ipairs({"CurrentItem","CurrentDispenseItem","CurrentDispenserItem","ActiveItem","Ghost","CurrentGhost"}) do
                    read(function()zeroDispenserItem(b,w[key])end)
                end
            end
            -- Hammer target upgrades (Nodes, Bunkers, Barricades, AT Gun, Repair Station, etc.)
            read(function()
                local tgt=w.CurrentUpgradeTarget
                local upg=obj(tgt) and tgt.UpgradeData and tgt.UpgradeData.Upgrades
                if upg then
                    for i=1,nitems(upg,16) do zeroUpgrade(b,upg[i]) end
                end
            end)
        end
        -- 2. Periodic sweep of all loaded DispenserItem_StructureBase & HLLUpgradeData assets
        -- Skipped when HLLBotFix C++ native BeginPlay hook is active (avoids 3x FindAllOf sweeps).
        if not b.nativeFix then
            if now>=(b.dispenserScanAt or 0) then
                b.dispenserScanAt=now+12.0
                for _,clsName in ipairs({"HLLDispenserItem_StructureBase","HLLDispenserItem"}) do
                    for _,a in ipairs(FindAllOf(clsName) or {}) do
                        read(function()zeroDispenserItem(b,a)end)
                    end
                end
            end
            if now>=(b.upgradeScanAt or 0) then
                b.upgradeScanAt=now+15.0
                for _,u in ipairs(FindAllOf("HLLUpgradeData") or {}) do
                    read(function()zeroUpgrade(b,u)end)
                end
            end
        end
    end
    local function teamPrefix(b,team)
        return effectiveFactionInfo(b,team,b.map).prefix
    end
    -- Permanent System Offensive-style Default Garrisons across ALL modes (NEVER deleted on sector shift!):
    --   * For each active Attack Strongpoint: 2 flanking Attack GRs (East & West or North & South) inside own zone.
    --   * For every owned Defense / newly Captured Strongpoint: 1 Defense GR right inside the Strongpoint black circle.
    -- All System GRs use EHLLDamageFilterType::DFT_PrePlacedGarrison (4): immune to bombs/tanks/artillery,
    -- removable ONLY by manual dismantling (holding F).
    local function isRemagenBridgeSector(b,target)
        if not b or not target or not target.at then return false end
        local m=tostring(b.map or ""):lower()
        if not (m:find("remagen",1,true) or m:find("rem_l_",1,true) or m:find("rem_s_",1,true)) then
            return false
        end
        -- Remagen middle sector (Row 3 / Order 2: Ludendorff Bridge) or any Rhine water-split strongpoint
        if (target.order or -1)==2 then return true end
        return isWaterSplitArea(b,target.at.X,target.at.Y,(target.rad or 3500)+12000)
    end
    local function sysFloor(b,ctx,x,y,minNormalZ,allowBridge)
        local topZ=60000
        local maxLayers=allowBridge and 5 or 1
        local lastWhy=nil
        for layer=1,maxLayers do
            local hit={}
            b.queries=b.queries+1
            if not b.sys:LineTraceSingle(ctx,v3(x,y,topZ),v3(x,y,-30000),b.traceChannel or 0,false,{},0,hit,true,clearColor,clearColor,0) then
                return nil,lastWhy
            end
            local pos=vec(hit.ImpactPoint) or vec(hit.Location)
            local normal=vec(hit.ImpactNormal)
            if not pos or not normal then return nil,lastWhy end
            local part=resolve(hit.Component)
            local actor=resolve(hit.Actor) or (part and read(function()return part:GetOwner()end))
            if normal.Z>=(minNormalZ or .84) then
                local bad,whyBad=isBadOrRoofSurface(b,ctx,pos,actor,part,allowBridge==true,allowBridge==true)
                if not bad then return pos,short(actor) end
                lastWhy=whyBad
                if whyBad=="water" then return nil,"water" end
            end
            if not allowBridge then return nil,lastWhy end
            topZ=pos.Z-42
            if topZ<-25000 then break end
        end
        return nil,lastWhy
    end
    local function sysRoom(b,ctx,p,r)
        local a=step(p,0,0,r+32)
        b.queries=b.queries+1
        return b.sys:CapsuleTraceSingle(ctx,a,step(a,0,0,82),r,r+3,b.traceChannel or 0,false,{},0,{},true,clearColor,clearColor,0)==false
    end
    -- Exact playable map bounds from HLL native UMapMeta grid + TurnBackAreas (with 35m safe anchor inset).
    local function mapBounds(b)
        local bb=computePlayableMapBounds(b)
        return bb
    end
    local function clampToMap(b,x,y)
        local bb=mapBounds(b)
        if not bb then return x,y,false end
        local nx=math.max(bb.minX,math.min(bb.maxX,x))
        local ny=math.max(bb.minY,math.min(bb.maxY,y))
        return nx,ny,(nx~=x or ny~=y)
    end
    local function sysSite(b,ctx,x,y,relaxed,wideGap,bridgeLine,team,isBlackCircle)
        -- Universal hard boundary + bot spawn-ring + TurnBackArea + sector-lock gate BEFORE any raycast!
        local edgeMargin=isBlackCircle and 1500 or 2000
        local okBounds,oobWhy=isSafePlayableGRPos(b,team or 0,x,y,edgeMargin)
        if not okBounds then return nil,"oob" end
        local minNZ=relaxed and .72 or .84
        local roomR=relaxed and 102 or 142
        local p,surfName=sysFloor(b,ctx,x,y,minNZ,bridgeLine==true)
        if not p then return nil,(surfName=="water") and "water" or "floor" end
        -- Guard center AND 5m 4-way halo (+-450cm N/S/E/W) against water / canal drop-offs!
        if isPointOrHaloUnderwater(b,ctx,p,450) then return nil,"water" end
        if not sysRoom(b,ctx,p,roomR) then return nil,"room" end
        -- Keep wide spacing between Attack/Rear GRs (110m/95m) on open maps, tightened to 68m/58m along
        -- Remagen's narrow bridge-line corridor so staggered GRs sit cleanly on the bridge approach!
        local grGap
        if bridgeLine then
            grGap=wideGap and (relaxed and 5800 or 6800) or (relaxed and 5000 or 5500)
        else
            grGap=wideGap and (relaxed and 9500 or 11000) or (relaxed and 5500 or 6000)
        end
        local sp=b.state.RegisteredSpawns
        for i=1,nitems(sp,512) do
            local a=sp[i]
            local at=loc(a)
            if at then
                local isGrSp=kind(a,"/Script/HLL.Garrison")
                local minGap=isGrSp and grGap or (relaxed and 2200 or 2600)
                if dist(p,at)<minGap then return nil,"spacing" end
            end
        end
        -- Check walkable exits around the garrison footprint (reject immediately if any cardinal exit lands in water!)
        local footDz=relaxed and 65 or 42
        local exitDz=relaxed and 85 or 60
        local exitR=relaxed and 36 or 44
        local exits=0
        for i=0,3 do
            local ang=i*math.pi/2
            local dx,dy=math.cos(ang),math.sin(ang)
            local f,fWhy=sysFloor(b,ctx,p.X+dx*148,p.Y+dy*148,minNZ,bridgeLine==true)
            if fWhy=="water" then return nil,"water" end
            local e,eWhy=nil,nil
            if f and math.abs(f.Z-p.Z)<=footDz then
                e,eWhy=sysFloor(b,ctx,p.X+dx*320,p.Y+dy*320,minNZ,bridgeLine==true)
                if eWhy=="water" then return nil,"water" end
            end
            if e and math.abs(e.Z-p.Z)<=exitDz and sysRoom(b,ctx,e,exitR) then
                exits=exits+1
            end
        end
        if exits<1 then return nil,"exit" end
        -- Check EVERY spawn-ring point (all 8 angles at 450..620cm) with isPointUnderwater so a GR NEVER sits
        -- on a narrow submerged lip where bots spawn into water, AND require >= 4 dry walkable ring exits (3 relaxed)!
        local vols=scanWaterVolumes(b)
        local hasVols=(#vols>0)
        local ringN=8
        local needRing=bridgeLine and 2 or (relaxed and 3 or 4)
        local ringDz=relaxed and 130 or 115
        local ringOk=0
        for i=0,ringN-1 do
            local ang=i*(math.pi*2/ringN)
            local ringR=bridgeLine and 320 or (450+(i%3)*85)
            local rx,ry=p.X+math.cos(ang)*ringR,p.Y+math.sin(ang)*ringR
            if isPointUnderwater(b,ctx,v3(rx,ry,p.Z),0,hasVols) then return nil,"water" end
            local rp,rWhy=sysFloor(b,ctx,rx,ry,.70,bridgeLine==true)
            if rWhy=="water" then return nil,"water" end
            if not rp and hasVols and not bridgeLine then
                local overXY,vTopZ=pointOverWaterVolXY(vols,rx,ry,0)
                if overXY and vTopZ and p.Z<=vTopZ+150 then return nil,"water" end
            end
            if rp and math.abs(rp.Z-p.Z)<=ringDz and sysRoom(b,ctx,rp,exitR) then
                ringOk=ringOk+1
            end
        end
        if ringOk<needRing then return nil,"exit" end
        p._surf=surfName
        p._ringOk=ringOk
        return p,nil
    end
    local function hqCenter(bases,team)
        local list=bases and bases[team]
        if not list or #list==0 then return end
        local sx,sy,sz=0,0,0
        for _,h in ipairs(list) do sx=sx+h.at.X;sy=sy+h.at.Y;sz=sz+h.at.Z end
        return v3(sx/#list,sy/#list,sz/#list)
    end
    local function sysAnchor(b,bases,team,target,flankSign)
        local ownHQ=hqCenter(bases,team)
        local oppHQ=hqCenter(bases,3-team)
        if not ownHQ then return end
        if not oppHQ and flankSign~=2 and flankSign~=0 then return end
        local dx,dy
        if oppHQ then dx,dy=ownHQ.X-oppHQ.X,ownHQ.Y-oppHQ.Y
        else dx,dy=ownHQ.X-target.at.X,ownHQ.Y-target.at.Y end
        local isVertical=math.abs(dy)>=math.abs(dx)
        local ax,ay,cx,cy
        if isVertical then
            -- Vertical (N-S) map: frontline advances along Y; dual Attack GRs sit East (+X) & West (-X) of Strongpoint!
            ax,ay=0,(dy>=0 and 1 or -1)
            cx,cy=1,0
        else
            -- Horizontal (E-W) map: frontline advances along X; dual Attack GRs sit North (-Y) & South (+Y) of Strongpoint!
            ax,ay=(dx>=0 and 1 or -1),0
            cx,cy=0,1
        end
        local hqProj=ownHQ.X*ax+ownHQ.Y*ay
        local oppProj=oppHQ and (oppHQ.X*ax+oppHQ.Y*ay) or (target.at.X*ax+target.at.Y*ay-80000)
        local tProj=target.at.X*ax+target.at.Y*ay
        local tCross=target.at.X*cx+target.at.Y*cy
        local isRemBridge=isRemagenBridgeSector(b,target)
        local isRemMidBridge=isRemBridge and ((target.order or -1)==2)
        local function pushPastWaterProj(startProj,stepCm,maxSteps)
            local vols=scanWaterVolumes(b)
            if not vols or #vols==0 then return startProj end
            local p=startProj
            local st=stepCm or 2000
            for _=1,(maxSteps or 18) do
                local wx=p*ax+tCross*cx
                local wy=p*ay+tCross*cy
                if not pointOverWaterVolXY(vols,wx,wy,1500) then return p end
                p=p+st
            end
            return p
        end
        if flankSign==0 then
            -- Black-circle Defense GR: anchor right inside the Strongpoint black circle (~25m toward own HQ;
            -- on Remagen Bridge, tight +18m along the bridge centerline!).
            -- When the black circle sits near a map edge, bias gently inward so probes hit safe playable ground first!
            local aProj=tProj+(isRemBridge and 1800 or 2500)
            local axPos=aProj*ax+tCross*cx
            local ayPos=aProj*ay+tCross*cy
            local _,raw=computePlayableMapBounds(b)
            if raw and not isRemBridge then
                local biasMax=math.min(2200,(target.rad or 3500)*0.55)
                if axPos<raw.minX+4500 then axPos=math.min(target.at.X+biasMax,raw.minX+4500)
                elseif axPos>raw.maxX-4500 then axPos=math.max(target.at.X-biasMax,raw.maxX-4500) end
                if ayPos<raw.minY+4500 then ayPos=math.min(target.at.Y+biasMax,raw.minY+4500)
                elseif ayPos>raw.maxY-4500 then ayPos=math.max(target.at.Y-biasMax,raw.maxY-4500) end
            end
            return v3(axPos,ayPos,0),ax,ay,cx,cy
        end
        local stripW=read(function()
            local meta=b.state and b.state.CachedMapMeta
            if not obj(meta) then return nil end
            local v=isVertical and meta:GetSectorHeight() or meta:GetSectorWidth()
            return (type(v)=="number" and v>10000 and v<100000) and v or nil
        end)
        if flankSign==2 or flankSign==21 or flankSign==-21 then
            -- Rear / Angled-Rear-Flank Defense GR (def_rear / def_rear_l / def_rear_r) across BOTH Offensive & Warfare!
            -- flankSign==2: straight behind strongpoint; flankSign==21/-21: wide +-95m angled rear flanks for large armies!
            local rim=math.max(2500,math.min(6000,target.rad or 3500))
            local frontBorderProj
            local st=b.state
            if obj(st) then
                local tOrder=target.order
                local byOrder={}
                local a=st.m_sectors
                for i=1,nitems(a,128) do
                    local s=a[i]
                    local hasB=read(function() local bs=s.CaptureBoosters; return nitems(bs,16)>0 end,false)
                    if (s.SectorIndex~=st.AxisHQSectorIndex and s.SectorIndex~=st.AlliedHQSectorIndex) or hasB or s.bCanBeCapturedByAxisTeam or s.bCanBeCapturedByAlliedTeam then
                        local xy=s.WorldLocation2D
                        if xy and type(xy.X)=="number" and type(xy.Y)=="number" then
                            local ord=s.Order or 0
                            local pr=xy.X*ax+xy.Y*ay
                            local g=byOrder[ord]
                            if not g then g={sum=0,cnt=0};byOrder[ord]=g end
                            g.sum=g.sum+pr;g.cnt=g.cnt+1
                        end
                    end
                end
                local curBand=byOrder[tOrder]
                if curBand and curBand.cnt>0 then
                    local curCenter=curBand.sum/curBand.cnt
                    local bestOppGap=math.huge
                    local oppCenter
                    for ord,g in pairs(byOrder) do
                        if ord~=tOrder and g.cnt>0 then
                            local c=g.sum/g.cnt
                            local gap=curCenter-c -- positive when strip c is toward oppHQ (enemy side)
                            if gap>8000 and gap<bestOppGap then
                                bestOppGap=gap;oppCenter=c
                            end
                        end
                    end
                    if oppCenter then frontBorderProj=(curCenter+oppCenter)*0.5
                    else frontBorderProj=curCenter-(stripW or 39680)*0.5 end
                end
            end
            local rearDistCm=math.max(3000,math.min(30000,((b.opt and b.opt.DefRearGrDist) or 100)*100))
            local isSideRear=(flankSign==21 or flankSign==-21)
            local sideRearSign=(flankSign==-21) and -1 or 1
            local minFriendlyProj=frontBorderProj and math.max(tProj+1500,frontBorderProj+2000) or (tProj+1500)
            local desiredProj,anchorCross
            if isRemMidBridge then
                -- Remagen Ludendorff Bridge Defense Rear GRs: place directly at defending team's dry walkable bridge end
                -- (+175m / +185m / +255m from bridge center) so reinforcements immediately flood back onto the bridge!
                local rearOff=(flankSign==2) and 17500 or ((flankSign==-21) and 18500 or 25500)
                desiredProj=tProj+rearOff
                anchorCross=tCross+(isSideRear and (sideRearSign*700) or ((ay<0) and 600 or 0))
                minFriendlyProj=tProj+15000
            elseif isRemBridge then
                -- Non-middle Remagen river-adjacent strongpoint: push rear GRs past Rhine water volume along axis.
                local baseRear=pushPastWaterProj(tProj+rim+math.max(6000,rearDistCm),2000,16)
                local extraDepth=(flankSign==21) and 8500 or ((flankSign==-21) and 17000 or 0)
                desiredProj=baseRear+extraDepth
                anchorCross=tCross+(isSideRear and (sideRearSign*2200) or 0)
            else
                desiredProj=tProj+rim+(isSideRear and math.max(4500,rearDistCm*0.75) or rearDistCm)
                anchorCross=tCross+(isSideRear and (sideRearSign*9500) or 0)
            end
            local anchorProj=desiredProj
            local bb=mapBounds(b)
            if bb then
                local sgn=(ax~=0) and ax or ay
                local aMin=(ax~=0) and bb.minX or bb.minY
                local aMax=(ax~=0) and bb.maxX or bb.maxY
                local projMin=math.min(aMin*sgn,aMax*sgn)
                local projMax=math.max(aMin*sgn,aMax*sgn)
                local cMin=(cx~=0) and bb.minX or bb.minY
                local cMax=(cx~=0) and bb.maxX or bb.maxY
                local midCross=(cMin+cMax)*0.5
                local maxRearProj=projMax-1500
                if hqProj-2500>tProj+1500 then maxRearProj=math.min(maxRearProj,hqProj-2500) end
                anchorProj=math.max(projMin,math.min(maxRearProj,anchorProj))
                if anchorProj<minFriendlyProj then anchorProj=math.min(projMax,minFriendlyProj) end
                if isSideRear and not isRemBridge then
                    -- Edge strongpoint guard for def_rear_l / def_rear_r: if the outer wing would leave the playable map
                    -- (or get squeezed against the edge wall), flip & stagger it strictly INWARD instead of hugging the border!
                    local rawCross=anchorCross
                    local clampedCross=math.max(cMin,math.min(cMax,rawCross))
                    local pushedOut=math.abs(rawCross-clampedCross)>1500
                    local testX=anchorProj*ax+clampedCross*cx
                    local testY=anchorProj*ay+clampedCross*cy
                    if pushedOut or not isSafePlayableGRPos(b,team,testX,testY,2200) then
                        local inwardDir=(tCross<=midCross) and 1 or -1
                        anchorCross=math.max(cMin,math.min(cMax,tCross+inwardDir*6500))
                        local deeperProj=math.min(maxRearProj,anchorProj+6000)
                        if deeperProj>=minFriendlyProj then anchorProj=deeperProj end
                    else
                        anchorCross=clampedCross
                    end
                else
                    anchorCross=math.max(cMin,math.min(cMax,anchorCross))
                end
                -- If the rear map/HQ boundary forced anchorProj too close to the black circle (e.g. last edge sector!),
                -- shift laterally strictly INWARD toward map center so bots never spawn behind the map border!
                if anchorProj<tProj+rim+math.min(2500,rearDistCm*0.5) then
                    local sideDir=(tCross<=midCross) and 1 or -1
                    local latShift=isSideRear and (sideRearSign==sideDir and 11000 or 16500) or math.max(4800,math.min(rearDistCm,12000))
                    anchorCross=math.max(cMin,math.min(cMax,tCross+sideDir*(rim+latShift)))
                end
            elseif hqProj-2500>tProj+1500 then
                anchorProj=math.min(anchorProj,hqProj-2500)
            end
            return v3(anchorProj*ax+anchorCross*cx,anchorProj*ay+anchorCross*cy,0),ax,ay,cx,cy,minFriendlyProj
        end
        -- Compute EXACT friendly Blue-Zone frontline border using st.m_sectors strips + CachedMapMeta!
        -- Never place Attack GRs inside the red/neutral sector: always >= 18m strictly inside friendly Blue Zone.
        local borderProj,cntAdj
        local st=b.state
        if obj(st) then
            local tOrder=target.order
            local sumT,cntT,sumAdj=0,0,0
            local adjOrder=nil
            local bestAdjGap=math.huge
            local a=st.m_sectors
            local nSec=nitems(a,128)
            -- First compute exact center of target's own Order strip and find closest friendly-side strip
            local byOrder={}
            for i=1,nSec do
                local s=a[i]
                local hasB=read(function() local bs=s.CaptureBoosters; return nitems(bs,16)>0 end,false)
                if (s.SectorIndex~=st.AxisHQSectorIndex and s.SectorIndex~=st.AlliedHQSectorIndex) or hasB or s.bCanBeCapturedByAxisTeam or s.bCanBeCapturedByAlliedTeam then
                    local xy=s.WorldLocation2D
                    if xy and type(xy.X)=="number" and type(xy.Y)=="number" then
                        local ord=s.Order or 0
                        local pr=xy.X*ax+xy.Y*ay
                        local g=byOrder[ord]
                        if not g then g={sum=0,cnt=0};byOrder[ord]=g end
                        g.sum=g.sum+pr;g.cnt=g.cnt+1
                    end
                end
            end
            local curBand=byOrder[tOrder]
            if curBand and curBand.cnt>0 then
                cntAdj=0
                local curCenter=curBand.sum/curBand.cnt
                local bestAnyGap=math.huge
                for ord,g in pairs(byOrder) do
                    if ord~=tOrder and g.cnt>0 then
                        local c=g.sum/g.cnt
                        local gap=c-curCenter -- positive means toward ownHQ (friendly Blue Zone!)
                        if math.abs(gap)>8000 and math.abs(gap)<bestAnyGap then bestAnyGap=math.abs(gap) end
                        if gap>8000 and gap<bestAdjGap then
                            bestAdjGap=gap;sumAdj=c;cntAdj=1
                        end
                    end
                end
                if cntAdj>0 then
                    borderProj=(curCenter+sumAdj)*0.5
                else
                    local w=stripW or (bestAnyGap<1e8 and bestAnyGap or 39680)
                    borderProj=curCenter+w*0.5
                end
            end
        end
        if not borderProj then
            local span=math.abs(hqProj-oppProj)
            local bandW=stripW or (span>140000 and 39680 or math.max(24000,span/4.2))
            local mapCenter=(hqProj+oppProj)*0.5
            local band=math.floor((tProj-mapCenter)/bandW+0.5)
            borderProj=mapCenter+(band+0.5)*bandW
        end
        local isHqSector=(cntAdj==0)
        local gmTypeA=obj(st) and read(function() return st.GameModeType end,0) or 0
        local isOffModeA=(gmTypeA==3) or (b.director and b.director.isOffensive) or (b.map and b.map:lower():find("_off",1,true)~=nil)
        local ownOwnedSectors=0
        for _,rs in ipairs(b.rows or {}) do
            if rs.team==team then ownOwnedSectors=ownOwnedSectors+1 end
        end
        local isOffInit=isOffModeA and (isHqSector or ownOwnedSectors==0)
        local hqGap=hqProj-tProj
        -- Strictly inside friendly Blue Zone (+20m behind border), never closer than 20m to the border!
        -- On Offensive Sector 0 (before attackers capture any sector), keep initial Attack GRs comfortably back
        -- in the attacker's starting HQ approach (~185..225m behind Flag 0, never forward on the defender's line!).
        local anchorProj=borderProj+2000
        local hqMargin=(isHqSector or isOffInit) and 2500 or 6000
        if anchorProj>hqProj-hqMargin then anchorProj=hqProj-hqMargin end
        if isOffInit then
            -- Never pull initial Offensive Attack GRs too close to Flag 0 when HQ sits >= 190m back (e.g. Smolensk),
            -- and still cap extreme >= 260..350m maps around ~220m so march distance stays practical.
            local maxOffInit=22500
            if anchorProj>tProj+maxOffInit then anchorProj=tProj+22000 end
            if hqGap>=19000 then
                local minOffInit=math.min(hqProj-2800,tProj+18500)
                if anchorProj<minOffInit then anchorProj=minOffInit end
            elseif hqGap>=13000 then
                local minOffInit=math.min(hqProj-2500,tProj+math.floor(hqGap*0.72))
                if anchorProj<minOffInit then anchorProj=minOffInit end
            end
        elseif isHqSector and anchorProj>tProj+16500 then
            anchorProj=tProj+15500
        end
        local bb=mapBounds(b)
        if bb then
            local aMin=(ax~=0) and bb.minX or bb.minY
            local aMax=(ax~=0) and bb.maxX or bb.maxY
            local sgn=(ax~=0) and ax or ay
            local world=anchorProj*sgn
            world=math.max(aMin,math.min(aMax,world))
            anchorProj=world*sgn
        end
        -- Wide frontline spacing for Attack GRs:
        --   * flankSign == +1 / -1 (atk1/atk2): 105..150m laterally (95..130m on Offensive opening)
        --   * flankSign == 3 (atk3 for large armies >=42 bots/team): centered deeper behind border!
        local isCenterAtk3=(flankSign==3)
        local flankCross
        if isRemMidBridge then
            -- Remagen Ludendorff Bridge Opening GRs: place BOTH teams' atk1 DIRECTLY AT THE TWO WALKABLE BRIDGE ENDS
            -- (+175m North/South from bridge center, right on the dry bridgehead road entrances past the water & piers!)
            -- and atk2/atk3 tightly staggered at +245m / +315m (70m spacing > 68m grGap -> 0 spacing failures, 0 cliff spawns!).
            if flankSign==1 then
                anchorProj=tProj+17500
                flankCross=tCross+((ay<0) and 600 or 0)
            elseif flankSign==-1 then
                anchorProj=tProj+24500
                flankCross=tCross+((ay<0) and 800 or -600)
            else
                anchorProj=tProj+31500
                flankCross=tCross
            end
            if anchorProj>hqProj-hqMargin then anchorProj=hqProj-hqMargin end
        elseif isRemBridge then
            -- Remagen non-middle river-split sector: push baseDryProj past Rhine onto dry approach bank.
            local baseDryProj=pushPastWaterProj(anchorProj,2000,16)
            if flankSign==1 then
                anchorProj=baseDryProj+1500
                flankCross=tCross+2200
            elseif flankSign==-1 then
                anchorProj=baseDryProj+10500
                flankCross=tCross-2200
            else
                anchorProj=baseDryProj+19500
                flankCross=tCross
            end
            if anchorProj>hqProj-hqMargin then anchorProj=hqProj-hqMargin end
        else
            if isCenterAtk3 then
                anchorProj=anchorProj+(isOffInit and 3200 or 5200)
                if anchorProj>hqProj-hqMargin then anchorProj=hqProj-hqMargin end
            end
            local lateral=isCenterAtk3 and 0 or (isOffInit and math.max(9500,math.min(13000,(target.rad or 3000)+7000)) or math.max(10500,math.min(15000,(target.rad or 3000)+8500)))
            local dLong=math.abs(anchorProj-tProj)
            local minAtkStandoff=isOffInit and (hqGap>=19000 and 18500 or 14000) or (isHqSector and 13500 or 13200)
            if not isCenterAtk3 and math.sqrt(dLong*dLong+lateral*lateral)<minAtkStandoff then
                lateral=math.max(lateral,math.sqrt(math.max(0,minAtkStandoff*minAtkStandoff-dLong*dLong)))
            end
            flankCross=tCross+(isCenterAtk3 and 0 or (flankSign*lateral))
            -- Keep strictly inside the playable map: if this flank would leave safe playable bounds (or hit a TurnBackArea)
            -- or squeeze too close to the black circle (<125m standoff / <60m lateral clearance), steer it strictly INWARD
            -- and stagger depth slightly so sibling Attack GRs stay well spaced inside the playable map!
            if bb then
                local cMin=(cx~=0) and bb.minX or bb.minY
                local cMax=(cx~=0) and bb.maxX or bb.maxY
                if isCenterAtk3 then
                    flankCross=math.max(cMin,math.min(cMax,flankCross))
                else
                    local candX=anchorProj*ax+flankCross*cx
                    local candY=anchorProj*ay+flankCross*cy
                    if flankCross<cMin or flankCross>cMax or not isSafePlayableGRPos(b,team,candX,candY,2200) then
                        local clamped=math.max(cMin,math.min(cMax,flankCross))
                        local clampedLat=math.abs(clamped-tCross)
                        local clX=anchorProj*ax+clamped*cx
                        local clY=anchorProj*ay+clamped*cy
                        local okEdge=clampedLat>=(target.rad or 3000)+3500
                            and math.sqrt(dLong*dLong+clampedLat*clampedLat)>=12500
                            and isSafePlayableGRPos(b,team,clX,clY,2200)
                        if okEdge then
                            flankCross=clamped
                        else
                            flankCross=math.max(cMin,math.min(cMax,tCross-flankSign*(lateral+6500)))
                            local stagProj=anchorProj+4000
                            if stagProj<=hqProj-hqMargin then
                                local aMin=(ax~=0) and bb.minX or bb.minY
                                local aMax=(ax~=0) and bb.maxX or bb.maxY
                                local sgn=(ax~=0) and ax or ay
                                local wP=math.max(aMin,math.min(aMax,stagProj*sgn))
                                anchorProj=wP*sgn
                            end
                        end
                    end
                end
            end
        end
        local minAtkDist = isRemMidBridge and 15000 or (isOffInit and (hqGap>=19000 and 17500 or 13000) or (isHqSector and 11800 or 12500))
        local minLongBehindTarget = isRemMidBridge and (tProj+15000)
            or (isOffInit and (hqGap>=19000 and (tProj+14500) or (tProj+math.max(5500,math.floor(hqGap*0.55)))))
            or (tProj+4500)
        return v3(anchorProj*ax+flankCross*cx,anchorProj*ay+flankCross*cy,0),ax,ay,cx,cy,minAtkDist,borderProj,minLongBehindTarget,isOffInit
    end
    local function spawnSysGR(b,team,target,p,now,slotKey,slotTag,relaxed,extraLog,siteRes)
        local faction=teamPrefix(b,team)
        local name=faction.."_Garrison"
        local cls=ref(b,"/Game/Blueprints/Spawns/"..name,true)
        if not obj(cls) then
            if not b["sysgr_cls_"..name] then
                once(b,"sysgr_cls_"..name,"unavailable system GR "..name)
                botFixLog(("SystemGR FAIL [%s] team=%d (%s) flag=%s reason=missing_class"):format(
                    tostring(slotTag),team,name,tostring(target.key)))
            end
            return
        end
        local pose=trans(p,bearing(p,target.at))
        local a=create(b.game,b.gm,cls,pose,b.gm,2)
        if not obj(a) then
            if not b["sysgr_create_"..slotKey] then
                b["sysgr_create_"..slotKey]=true
                botFixLog(("SystemGR FAIL [%s] team=%d (%s) flag=%s reason=create_nil"):format(
                    tostring(slotTag),team,name,tostring(target.key)))
            end
            return
        end
        local isFlank=(slotTag=="atk_flank" or slotTag=="atk_flank_l" or slotTag=="atk_flank_r")
        local r={actor=a,key=id(a),team=team,flag=target.key,tag=slotTag,goal=target.at,at=p,born=now,sys=true,flank=isFlank,waterRev=b.waterFileRev,waterCnt=(b.waterVolumes and #b.waterVolumes or 0)}
        local ok,err=pcall(function()
            assert(kind(a,"/Script/HLL.Garrison"),"unexpected system GR class")
            a.m_OwningTeam=team
            a.WaveIntervalSeconds=2.0
            a.DamageFilterType=4 -- EHLLDamageFilterType::DFT_PrePlacedGarrison (manual dismantle ONLY!)
            if not isFlank then
                pcall(function() a.bCanBeRemovedByCommander=false end)
            end
            finish(b.game,a,pose)
            a.m_OwningTeam=team
            a.WaveIntervalSeconds=2.0
            a.DamageFilterType=4
            if not isFlank then
                pcall(function() a.bCanBeRemovedByCommander=false end)
            end
            local at=loc(a)
            local dxy=at and dist(at,p) or 999999
            local dz=at and math.abs(at.Z-p.Z) or 999999
            local curTeam=read(function()return a.m_OwningTeam end)
            assert(at and dxy<350 and dz<180 and curTeam==team,
                ("invalid system GR placement dxy=%.0f dz=%.0f team=%s/%d"):format(dxy,dz,tostring(curTeam),team))
            r.at=at
        end)
        if not ok then
            destroy(r)
            if not b["sysgr_fail_"..slotKey] then
                once(b,"sysgr_fail_"..slotKey,"system GR rejected ("..slotKey.."): "..tostring(err):sub(-140))
                botFixLog(("SystemGR FAIL [%s] team=%d (%s) flag=%s reason=spawn_rejected detail=%s"):format(
                    tostring(slotTag),team,name,tostring(target.key),tostring(err):gsub("[\r\n]"," "):sub(-120)))
            end
            return
        end
        b.sysGRs[slotKey]=r
        local centerDist=dist(r.at,target.at)/100
        local rearInfo=""
        if slotTag=="def_rear" or slotTag=="def_rear_l" or slotTag=="def_rear_r" then
            local rimM=math.max(25,math.min(60,(target.rad or 3500)/100))
            rearInfo=(" rearOfRim=%.0fm"):format(math.max(0,centerDist-rimM))
        end
        local surfInfo=p._surf and (" surf="..tostring(p._surf)) or ""
        local relaxInfo=relaxed and " relaxed=true" or ""
        local resInfo=""
        if siteRes then
            resInfo=(" inWater=%d navConn=%d waterBlk=%d"):format(
                siteRes.inWater or 0,siteRes.navConnected or 0,siteRes.straightWaterBlocked or 0)
        end
        local extraStr=(type(extraLog)=="string" and extraLog~="") and extraLog or ""
        if isFlank then
            b.directorDue=0
            botFixLog(("SystemGR [%s] spawned team=%d (%s) flag=%s dist=%.0fm at=%.0f,%.0f,%.0f%s%s%s normalDismantleable=true%s"):format(
                slotTag,team,name,tostring(target.key),centerDist,r.at.X,r.at.Y,r.at.Z,surfInfo,resInfo,extraStr,relaxInfo))
        else
            botFixLog(("SystemGR [%s] spawned team=%d (%s) flag=%s dist=%.0fm%s at=%.0f,%.0f,%.0f%s%s%s dft=4 permanent=true%s"):format(
                slotTag,team,name,tostring(target.key),centerDist,rearInfo,r.at.X,r.at.Y,r.at.Z,surfInfo,resInfo,extraStr,relaxInfo))
        end
        return true
    end
    local function flankClearOfEnemy(b,team,px,py,minD)
        local cand=v3(px,py,0)
        local enemyTeam=3-team
        minD=minD or 3000 -- 100m red-zone GR lock disabled; 30m close-contact placement safety only
        if b.humanSide==enemyTeam and b.here and dist(cand,b.here)<minD then return false,"human" end
        for _,q in ipairs(b.slots or {}) do
            if q.alive and q.team==enemyTeam and q.pos and dist(cand,q.pos)<minD then return false,"bot" end
        end
        for _,v in pairs(b.vehicles or {}) do
            if v and v.team==enemyTeam and v.pos and liveObj(b,v.actor) and dist(cand,v.pos)<minD then
                return false,"veh"
            end
        end
        local sp=liveObj(b,b.state) and read(function() return b.state.RegisteredSpawns end) or nil
        if sp then
            local nSp=read(function() return nitems(sp,512) end,0)
            for i=1,nSp do
                local a=read(function() return sp[i] end)
                if liveObj(b,a) and kind(a,"/Script/HLL.Garrison") and read(function() return a.m_OwningTeam end,0)==enemyTeam then
                    local at=loc(a)
                    if at and dist(cand,at)<minD then return false,"enemy_gr" end
                end
            end
        end
        for _,sr in pairs(b.sysGRs or {}) do
            if sr and not sr.dismantled and sr.team==enemyTeam and sr.at and dist(cand,sr.at)<minD then
                return false,"enemy_sysgr"
            end
        end
        return true,nil
    end
    -- Resolve a verified DRY ground reference point inside a strongpoint (crucial for water-split sectors
    -- like Canal Crossing where target.at itself sits in the canal water!).
    local function resolveTargetDryGoal(b,ctx,target)
        if not target or not target.at then return v3(0,0,0) end
        b.targetDryGoal=b.targetDryGoal or {}
        -- Prefer any already-placed dry [def]/[atk_cap] SystemGR inside this strongpoint
        for t=1,2 do
            for _,tag in ipairs({"def","atk_cap"}) do
                local sr=b.sysGRs and b.sysGRs[t..":"..tostring(target.key)..":"..tag]
                if sr and not sr.dismantled and sr.at and not isPointOrHaloUnderwater(b,ctx,sr.at,450) then
                    b.targetDryGoal[target.key]=sr.at
                    return sr.at
                end
            end
        end
        local cached=b.targetDryGoal[target.key]
        if cached then return cached end
        local p0=sysFloor(b,ctx,target.at.X,target.at.Y,.65)
        if p0 and not isPointOrHaloUnderwater(b,ctx,p0,450) then
            b.targetDryGoal[target.key]=p0
            return p0
        end
        local vols=scanWaterVolumes(b)
        local maxR=math.max(2400,math.min(6000,(target.rad or 3500)*0.95))
        local bestP,bestScore=nil,-1e9
        for i=1,24 do
            if b.queries>=26 then break end
            local ang=i*2.39996323
            local rad=500+math.floor(i/3)*480
            if rad>maxR then rad=maxR end
            local px=target.at.X+math.cos(ang)*rad
            local py=target.at.Y+math.sin(ang)*rad
            local p=sysFloor(b,ctx,px,py,.68)
            if p and not isPointOrHaloUnderwater(b,ctx,p,450) then
                local wClear,nearTopZ=nearestWaterInfo(vols,p.X,p.Y)
                local elev=nearTopZ and (p.Z-nearTopZ) or 200
                local sc=elev*3.0+math.min(wClear or 0,3000)*0.4-rad*0.15
                if sc>bestScore then bestScore=sc;bestP=p end
            end
        end
        if bestP then
            b.targetDryGoal[target.key]=bestP
            return bestP
        end
        return v3(target.at.X,target.at.Y,target.at.Z or 0)
    end
    local function adoptExistingDefGR(b,team,target,slotKey,slotTag,maxDist,now)
        local sp=liveObj(b,b.state) and read(function() return b.state.RegisteredSpawns end) or nil
        if not sp then return false end
        local claimed={}
        for _,sr in pairs(b.sysGRs or {}) do
            if sr and sr.key then claimed[sr.key]=true end
        end
        local bestA,bestK,bestAt,bestD
        b.grDryCache=b.grDryCache or {}
        local nSp=read(function() return nitems(sp,512) end,0)
        for i=1,nSp do
            local a=read(function() return sp[i] end)
            if liveObj(b,a) and kind(a,"/Script/HLL.Garrison") and read(function() return a.m_OwningTeam end,0)==team then
                local k=id(a)
                if k and not claimed[k] then
                    local at=loc(a)
                    -- Check distance FIRST (0 raycasts!) before checking water! Previously checking
                    -- isPointOrHaloUnderwater on every distant PreplacedGarrison burned 30-42 queries/tick
                    -- on maps with 0 water volumes (e.g. Elsenborn/Mortain/Smolensk Offensive), exceeding
                    -- b.queries>=24 and completely starving all defender [def]/[def_rear] SystemGRs!
                    if at then
                        local d=dist(at,target.at)
                        if d<=maxDist and (not bestD or d<bestD) then
                            local isDry=b.grDryCache[k]
                            if isDry==nil then
                                isDry=not isPointOrHaloUnderwater(b,b.gm,at,450)
                                b.grDryCache[k]=isDry
                            end
                            if isDry then
                                bestA=a;bestK=k;bestAt=at;bestD=d
                            end
                        end
                    end
                end
            end
        end
        if not bestA then return false end
        read(function()
            if bestA.WaveIntervalSeconds~=2.0 then bestA.WaveIntervalSeconds=2.0 end
        end)
        b.sysGRs[slotKey]={actor=bestA,key=bestK,team=team,flag=target.key,tag=slotTag,goal=target.at,at=bestAt,born=now,sys=true,adopted=true}
        botFixLog(("SystemGR [%s] adopted native team=%d (%s) flag=%s dist=%.0fm at=%.0f,%.0f,%.0f dft=%s"):format(
            slotTag,team,short(bestA),tostring(target.key),bestD/100,bestAt.X,bestAt.Y,bestAt.Z,
            tostring(read(function() return bestA.DamageFilterType end,4))))
        return true
    end
    -- Strictly shallow/lateral cross-river angles ONLY (never +80..+170 deg deep behind enemy strongpoint!)
    local crossRiverRedAnglesDeg={-20,-5,10,25,-35,40,50}
    local crossRiverRedRadii={11800,12800,14000,15200}
    local function ensureSysGR(b,ctx,bases,team,target,slotTag,flankSign,now)
        if not target then return end
        local slotKey=team..":"..tostring(target.key)..":"..slotTag
        local r=b.sysGRs[slotKey]
        if r then
            if not r.dismantled then
                if liveObj(b,r.actor) and id(r.actor)==r.key then
                    read(function()
                        if not r.adopted and r.actor.DamageFilterType~=4 then r.actor.DamageFilterType=4 end
                        if r.actor.WaveIntervalSeconds~=2.0 then r.actor.WaveIntervalSeconds=2.0 end
                    end)
                else
                    r.dismantled=true;r.actor=nil
                    botFixLog(("SystemGR [%s] team=%d flag=%s manually dismantled"):format(slotTag,team,tostring(target.key)))
                end
            end
            return
        end
        local isBlackCircle=(flankSign==0)
        local isRearDef=(flankSign==2 or flankSign==21 or flankSign==-21)
        local isAttackGR=(not isBlackCircle and not isRearDef)
        -- If vanilla Offensive mode already placed a dry friendly Default Garrison inside/on this strongpoint,
        -- adopt it instead of failing the 60m spacing rule or respawning a duplicate GR after dismantle!
        if isBlackCircle then
            local adoptRad=math.max(5800,(target.rad or 3500)+1800)
            if adoptExistingDefGR(b,team,target,slotKey,slotTag,adoptRad,now) then return end
        end
        local pr=b.sysProbe[slotKey]
        -- Helper: finalize an approved candidate via spawnSysGR
        local function finalizeCandidate(cand,res)
            local okSpawn=spawnSysGR(b,team,target,cand.p,now,slotKey,slotTag,cand.relaxed,cand.extraLog,res)
            if okSpawn then
                local sr=b.sysGRs[slotKey]
                if sr and cand.crossRiver then sr.crossRiver=true end
                if sr and cand.midCorridor then sr.midCorridor=true end
                if isBlackCircle then
                    b.targetDryGoal=b.targetDryGoal or {}
                    b.targetDryGoal[target.key]=cand.p
                end
                b.sysProbe[slotKey]=nil
                return true
            end
            if pr then pr.spawnFail=(pr.spawnFail or 0)+1 end
            return false
        end
        -- 1. If a candidate is already awaiting async C++ gr_site_req.txt confirmation, check its status FIRST!
        if pr and pr.pendingCand then
            local cand=pr.pendingCand
            local ipcStatus,res=requestGrSiteCheck(b,ctx,slotKey,cand.p,cand.goal,now,cand.mode,team)
            if ipcStatus=="pending" or ipcStatus=="busy" then return end
            pr.pendingCand=nil
            local ipc=getGrSiteIpc(b)
            ipc.results[slotKey]=nil
            local approved=true
            if res.outOfBounds and res.outOfBounds~=0 then
                approved=false
                pr.oobFail=(pr.oobFail or 0)+1
            elseif res.inWater==1 then
                approved=false
                pr.waterFail=(pr.waterFail or 0)+1
            elseif isAttackGR then
                local corrWater=corridorHasWaterVols(b,cand.p,cand.goal,8000)
                if cand.mode=="blue" then
                    if res.straightWaterBlocked==1 or (corrWater and res.fromCpp and res.navConnected==0) then
                        approved=false
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                    end
                elseif cand.mode=="cross_river_red" then
                    if res.straightWaterBlocked==1 then
                        approved=false
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                    elseif res.fromCpp and res.navConnected==0 and not cand.relaxed then
                        if not pr.fallbackRedCand then
                            pr.fallbackRedCand={p=cand.p,goal=cand.goal,relaxed=true,mode=cand.mode,extraLog=cand.extraLog,crossRiver=true,res=res}
                        end
                        approved=false
                    end
                elseif cand.mode=="mid_dry" then
                    if res.straightWaterBlocked==1 then
                        approved=false
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                    elseif corrWater and res.fromCpp and res.navConnected==0 and not cand.relaxed then
                        if not pr.fallbackMidCand then
                            pr.fallbackMidCand={p=cand.p,goal=cand.goal,relaxed=true,mode=cand.mode,extraLog=cand.extraLog,midCorridor=true,res=res}
                        end
                        approved=false
                    end
                elseif cand.mode=="mid_bridge" then
                    if res.straightWaterBlocked==1 and not (res.fromCpp and res.navConnected==1) then
                        approved=false
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                    end
                elseif cand.mode=="blue_fallback" then
                    if res.straightWaterBlocked==1 and not (res.fromCpp and res.navConnected==1) then
                        approved=false
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                    end
                end
            elseif isRearDef then
                if res.straightWaterBlocked==1 and not isRemagenBridgeSector(b,target) then
                    approved=false
                    pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                end
            end
            if approved then
                if finalizeCandidate(cand,res) then return end
            end
        end
        if b.queries>=24 then return end
        local anchor,ax,ay,cx,cy,minFriendlyProj,borderProj,minLongProj,isOffInit=sysAnchor(b,bases,team,target,flankSign)
        if not anchor then
            b.sysNoAnchor=b.sysNoAnchor or {}
            local na=b.sysNoAnchor[slotKey]
            if not na then
                b.sysNoAnchor[slotKey]={since=now,logged=false}
            elseif not na.logged and (now-na.since)>=5.0 then
                na.logged=true
                botFixLog(("SystemGR FAIL [%s] team=%d flag=%s reason=no_anchor"):format(
                    tostring(slotTag),team,tostring(target.key)))
            end
            return
        end
        if not pr then
            pr={
                idx=0,sweeps=0,zoneFail=0,siteFail=0,floorFail=0,roomFail=0,spacingFail=0,exitFail=0,
                waterFail=0,waterBlockFail=0,oobFail=0,spawnFail=0,clamped=0,failLogged=false,
                atkPhase=isAttackGR and "blue" or nil,blueTried=0,triedRed=false,triedMid=false
            }
            b.sysProbe[slotKey]=pr
        end
        -- Helper: queue candidate for async C++ gr_site_req.txt confirmation (returns true if queued/finished)
        local function submitCandidate(p,goalPos,relaxed,mode,extraLog,flags)
            local cand={
                p=p,goal=goalPos,relaxed=relaxed,mode=mode,extraLog=extraLog,
                crossRiver=flags and flags.crossRiver==true,
                midCorridor=flags and flags.midCorridor==true
            }
            local ipcStatus,res=requestGrSiteCheck(b,ctx,slotKey,p,goalPos,now,mode,team)
            if ipcStatus=="ready" and res then
                local ipc=getGrSiteIpc(b)
                ipc.results[slotKey]=nil
                if res.outOfBounds and res.outOfBounds~=0 then
                    pr.oobFail=(pr.oobFail or 0)+1
                    return false
                end
                if res.inWater==1 then
                    pr.waterFail=(pr.waterFail or 0)+1
                    return false
                end
                if isAttackGR then
                    local corrWater=corridorHasWaterVols(b,p,goalPos,8000)
                    if mode=="blue" and (res.straightWaterBlocked==1 or (corrWater and res.fromCpp and res.navConnected==0)) then
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        return false
                    elseif mode=="cross_river_red" and res.straightWaterBlocked==1 then
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        return false
                    elseif mode=="mid_dry" and res.straightWaterBlocked==1 then
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        return false
                    elseif mode=="mid_bridge" and res.straightWaterBlocked==1 and not (res.fromCpp and res.navConnected==1) then
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        return false
                    elseif mode=="blue_fallback" and res.straightWaterBlocked==1 and not (res.fromCpp and res.navConnected==1) then
                        pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        return false
                    end
                elseif isRearDef and res.straightWaterBlocked==1 and not isRemagenBridgeSector(b,target) then
                    pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                    return false
                end
                return finalizeCandidate(cand,res)
            end
            pr.pendingCand=cand
            return true
        end
        local isRemBridge=isRemagenBridgeSector(b,target)
        local rearRim=isRearDef and math.max(2500,math.min(6000,target.rad or 3500)) or 0
        local tProj=target.at.X*ax+target.at.Y*ay
        local tCross=target.at.X*cx+target.at.Y*cy
        local goalDry=isBlackCircle and target.at or resolveTargetDryGoal(b,ctx,target)
        -- 2. BLACK-CIRCLE DEFENSE GR IN WATER-SPLIT STRONGPOINTS (e.g. Canal Crossing & Remagen Ludendorff Bridge!):
        --    On Remagen Bridge, search tightly along the bridge centerline (allowing dry bridge deck/approach) first!
        if isBlackCircle and (isRemBridge or isWaterSplitArea(b,target.at.X,target.at.Y,target.rad)) then
            pr.scorePhase=pr.scorePhase or 1
            pr.scoredCands=pr.scoredCands or {}
            if pr.scoreReady then
                if #pr.scoredCands>0 then
                    local best=table.remove(pr.scoredCands,1)
                    local extra=(" dryEmbankment=%+.0fcm waterClear=%.0fm ring=%d/8"):format(
                        best.elevAbove or 0,(best.wClear or 0)/100,best.p._ringOk or 4)
                    submitCandidate(best.p,best.p,best.relaxed,"def_dry",extra,nil)
                    return
                else
                    pr.scoreReady=false
                    if pr.scorePhase==1 then
                        if adoptExistingDefGR(b,team,target,slotKey,slotTag,9500,now) then return end
                        pr.scorePhase=2;pr.idx=0
                    else
                        pr.scorePhase=1;pr.idx=0;pr.sweeps=(pr.sweeps or 0)+1
                        if not pr.failLogged then
                            pr.failLogged=true
                            botFixLog(("SystemGR FAIL [%s] team=%d flag=%s reason=water_split_def_exhausted water=%d site=%d spawn=%d"):format(
                                tostring(slotTag),team,tostring(target.key),pr.waterFail or 0,pr.siteFail or 0,pr.spawnFail or 0))
                        end
                        return
                    end
                end
            end
            local vols=scanWaterVolumes(b)
            local phaseProbes=36
            local relaxed=(pr.scorePhase==2)
            for _=1,4 do
                local idx=pr.idx
                pr.idx=idx+1
                local px,py
                if isRemBridge then
                    -- Remagen Bridge strongpoint GR: sweep strictly along the bridge centerline (lat 0..+-18m,
                    -- depth along bridge -15m..+65m toward own bridgehead) so it sits right on the bridge line!
                    local bLats={0,600,-600,1200,-1200,1800,-1800}
                    local bRow=math.floor(idx/#bLats)
                    local bCol=(idx%#bLats)+1
                    local bDepth=(not relaxed) and ((bRow-1)*1000) or (1200+bRow*1400)
                    px=target.at.X+ax*bDepth+cx*bLats[bCol]
                    py=target.at.Y+ay*bDepth+cy*bLats[bCol]
                elseif not relaxed then
                    local maxR=math.max(1800,math.min(6000,(target.rad or 3000)*0.90))
                    local ang=idx*2.39996323
                    local rad=math.min(maxR,400+math.floor(idx/3)*380)
                    -- Use inward-biased center on edge strongpoints so probes land inside playable half of black circle!
                    local baseX,baseY=target.at.X,target.at.Y
                    if not isSafePlayableGRPos(b,team,baseX,baseY,2800) then baseX,baseY=anchor.X,anchor.Y end
                    px=baseX+math.cos(ang)*rad
                    py=baseY+math.sin(ang)*rad
                else
                    local ang=idx*2.39996323
                    local rad=700+math.floor(idx/3)*460
                    local baseX,baseY=anchor.X,anchor.Y
                    px=baseX+math.cos(ang)*rad
                    py=baseY+math.sin(ang)*rad
                end
                -- Strictly REJECT out-of-bounds probes (never clamp onto map fence!)
                local validZone=isSafePlayableGRPos(b,team,px,py,1500)
                if not validZone then
                    pr.oobFail=(pr.oobFail or 0)+1
                elseif relaxed then
                    local pProj=px*ax+py*ay
                    local enemyLim=math.max(2200,(target.rad or 3000)*0.85)
                    if pProj<tProj-enemyLim then validZone=false end
                end
                if validZone then
                    local p,siteWhy=sysSite(b,ctx,px,py,relaxed,false,isRemBridge,team,true)
                    if p then
                        local wClear,nearTopZ=nearestWaterInfo(vols,p.X,p.Y)
                        local elevAbove=nearTopZ and (p.Z-nearTopZ) or 200
                        local dC=dist(p,target.at)
                        local sc=(elevAbove>=80 and 1200 or -1500)
                            +math.min(math.max(elevAbove,-100),450)*3.0
                            +math.min(wClear or 0,4000)*0.45
                            +(p._ringOk or 4)*150
                            +(dC<=(target.rad or 3000)*0.85 and 600 or -(dC-(target.rad or 3000)*0.85)*0.35)
                            +((p._surf and tostring(p._surf):lower():find("landscape",1,true)) and 200 or 0)
                        pr.scoredCands[#pr.scoredCands+1]={p=p,score=sc,elevAbove=elevAbove,wClear=wClear,relaxed=relaxed}
                    else
                        pr.siteFail=(pr.siteFail or 0)+1
                        if siteWhy=="water" then pr.waterFail=(pr.waterFail or 0)+1
                        elseif siteWhy=="oob" then pr.oobFail=(pr.oobFail or 0)+1
                        elseif siteWhy=="floor" then pr.floorFail=(pr.floorFail or 0)+1
                        elseif siteWhy=="room" then pr.roomFail=(pr.roomFail or 0)+1
                        elseif siteWhy=="spacing" then pr.spacingFail=(pr.spacingFail or 0)+1
                        elseif siteWhy=="exit" then pr.exitFail=(pr.exitFail or 0)+1 end
                    end
                else
                    pr.zoneFail=(pr.zoneFail or 0)+1
                end
                if pr.idx>=phaseProbes or #pr.scoredCands>=8 then
                    table.sort(pr.scoredCands,function(u,v) return u.score>v.score end)
                    pr.scoreReady=true
                    if #pr.scoredCands>0 then
                        local best=table.remove(pr.scoredCands,1)
                        local extra=(" dryEmbankment=%+.0fcm waterClear=%.0fm ring=%d/8"):format(
                            best.elevAbove or 0,(best.wClear or 0)/100,best.p._ringOk or 4)
                        submitCandidate(best.p,best.p,best.relaxed,"def_dry",extra,nil)
                    end
                    return
                end
                if b.queries>=28 then break end
            end
            return
        end
        -- 3. UNIVERSAL CROSS-RIVER SMART ATTACK GR PLACEMENT (atk1 / atk2 / atk3)
        if isAttackGR then
            -- Never place opening Attack GRs in enemy Red Zone:
            --   * Offensive Sector 0 (isOffInit): attackers haven't captured any sector yet -> stay strictly on attacker HQ side!
            --   * Warfare opening neutral mid-sector (target.team == 0): stay strictly in own friendly Blue Zone!
            --   * Remagen Bridge sector: stay strictly on bridgehead approach line!
            local forbidRedZoneAtk=isRemBridge or (isOffInit==true) or ((target.team or 0)==0)
            local function siblingHasCrossRiver()
                for _,oTag in ipairs({"atk1","atk2","atk3"}) do
                    if oTag~=slotTag then
                        local oKey=team..":"..tostring(target.key)..":"..oTag
                        local oGR=b.sysGRs and b.sysGRs[oKey]
                        local oPr=b.sysProbe and b.sysProbe[oKey]
                        if (oGR and oGR.crossRiver) or (oPr and oPr.atkPhase=="cross_river_red") then
                            return true
                        end
                    end
                end
                return false
            end
            local function enterCrossRiverRed()
                if forbidRedZoneAtk or slotTag=="atk3" or siblingHasCrossRiver() then
                    pr.atkPhase="blue_fallback";pr.idx=0;pr.triedRed=true
                    return
                end
                pr.atkPhase="cross_river_red";pr.idx=0;pr.triedRed=true
                botFixLog(("SystemGR [%s] cross-river red-zone mode team=%d flag=%s reason=water_blocked (water=%d segBlk=%d)"):format(
                    tostring(slotTag),team,tostring(target.key),pr.waterFail or 0,pr.waterBlockFail or 0))
            end
            local function enterMidCorridor()
                pr.atkPhase="mid_corridor";pr.idx=0;pr.triedMid=true
                botFixLog(("SystemGR [%s] mid-lane bridge-corridor mode team=%d flag=%s reason=water_blocked (water=%d segBlk=%d)"):format(
                    tostring(slotTag),team,tostring(target.key),pr.waterFail or 0,pr.waterBlockFail or 0))
            end
            for _=1,4 do
                local phase=pr.atkPhase or "blue"
                if phase=="blue" or phase=="blue_fallback" then
                    local idx=pr.idx
                    local totalP=48
                    pr.idx=(idx+1)%totalP
                    pr.blueTried=(pr.blueTried or 0)+1
                    local relaxed=(idx>=24) or (phase=="blue_fallback")
                    local row=math.floor(idx/6)
                    -- Always step +depth deeper toward ownHQ (dry Blue Zone), NEVER -depth into the river/Red Zone!
                    -- On Remagen middle bridge, use tighter 11m depth & 5.5m lateral grid so atk1 hits the bridge deck ends!
                    local depthStep=isRemBridge and 1100 or 1500
                    local depth=row*depthStep
                    local latIdx=(idx%6)
                    local latSign=(latIdx%2==0) and 1 or -1
                    local latStep=isRemBridge and 550 or 1500
                    local latMag=math.floor((latIdx+1)/2)*latStep
                    local px=anchor.X+ax*depth+cx*(latSign*latMag)
                    local py=anchor.Y+ay*depth+cy*(latSign*latMag)
                    -- Strictly reject out-of-bounds probes (never clamp onto map edge where bot spawn ring dies!)
                    -- If lateral sweep hit the edge wall, try the opposite (inward) lateral offset once before skipping.
                    local validZone=isSafePlayableGRPos(b,team,px,py,2000)
                    if not validZone and latMag>0 then
                        local ix=anchor.X+ax*depth+cx*(-latSign*latMag)
                        local iy=anchor.Y+ay*depth+cy*(-latSign*latMag)
                        if isSafePlayableGRPos(b,team,ix,iy,2000) then
                            px,py=ix,iy
                            validZone=true
                        end
                    end
                    if not validZone then
                        pr.oobFail=(pr.oobFail or 0)+1
                    else
                        if minFriendlyProj and dist(v3(px,py,0),target.at)<minFriendlyProj then validZone=false end
                        if validZone and minLongProj and (px*ax+py*ay)<minLongProj then validZone=false end
                    end
                    if not validZone then
                        pr.zoneFail=(pr.zoneFail or 0)+1
                    else
                        local p,siteWhy=sysSite(b,ctx,px,py,relaxed,true,isRemBridge,team,false)
                        if not p then
                            pr.siteFail=(pr.siteFail or 0)+1
                            if siteWhy=="water" then pr.waterFail=(pr.waterFail or 0)+1
                            elseif siteWhy=="oob" then pr.oobFail=(pr.oobFail or 0)+1
                            elseif siteWhy=="floor" then pr.floorFail=(pr.floorFail or 0)+1
                            elseif siteWhy=="room" then pr.roomFail=(pr.roomFail or 0)+1
                            elseif siteWhy=="spacing" then pr.spacingFail=(pr.spacingFail or 0)+1
                            elseif siteWhy=="exit" then pr.exitFail=(pr.exitFail or 0)+1 end
                        elseif isRemBridge and ((target.order or -1)==2) and ay<0 and p.Z<120 then
                            -- Reject sunken under-bridge embankment below Ludendorff Bridge north piers (Z=-145..-450)
                            pr.siteFail=(pr.siteFail or 0)+1
                            pr.floorFail=(pr.floorFail or 0)+1
                        elseif not isRemBridge and phase=="blue" and isSegmentWaterBlockedLua(b,ctx,p,goalDry) then
                            pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        else
                            local submitMode=isRemBridge and "remagen_bridge_atk" or (phase=="blue" and "blue" or "blue_fallback")
                            local submitExtra=isRemBridge and " remagenBridgeLine=true" or nil
                            if submitCandidate(p,goalDry,relaxed,submitMode,submitExtra,nil) then
                                return
                            end
                        end
                    end
                    -- Always try dry friendly Blue-Zone mid/opposite-flank corridor FIRST when water blocks a flank!
                    -- Never skip dry Blue Zone straight into enemy Red Zone over a single pond/creek!
                    if not isRemBridge and phase=="blue" and pr.blueTried>=16 and ((pr.waterBlockFail or 0)+(pr.waterFail or 0))>=4 then
                        enterMidCorridor()
                        return
                    end
                    if pr.idx==0 then
                        if not isRemBridge and phase=="blue" and ((pr.waterBlockFail or 0)+(pr.waterFail or 0))>0 then
                            enterMidCorridor()
                            return
                        end
                        pr.sweeps=(pr.sweeps or 0)+1
                        if not pr.failLogged then
                            pr.failLogged=true
                            botFixLog(("SystemGR FAIL [%s] team=%d flag=%s reason=probe%d_exhausted zone=%d oob=%d site=%d(w=%d,wb=%d,f=%d,r=%d,sp=%d,ex=%d) spawn=%d anchor=%.0f,%.0f"):format(
                                tostring(slotTag),team,tostring(target.key),totalP,pr.zoneFail or 0,pr.oobFail or 0,pr.siteFail or 0,
                                pr.waterFail or 0,pr.waterBlockFail or 0,pr.floorFail or 0,pr.roomFail or 0,pr.spacingFail or 0,pr.exitFail or 0,
                                pr.spawnFail or 0,anchor.X,anchor.Y))
                        end
                    end
                elseif phase=="cross_river_red" then
                    if forbidRedZoneAtk then
                        pr.atkPhase="blue_fallback";pr.idx=0;pr.triedRed=true
                        return
                    end
                    local nAng=#crossRiverRedAnglesDeg
                    local nRad=#crossRiverRedRadii
                    local totalRed=nAng*nRad
                    if pr.idx>=totalRed then
                        if pr.fallbackRedCand then
                            local fb=pr.fallbackRedCand;pr.fallbackRedCand=nil
                            if finalizeCandidate(fb,fb.res) then return end
                        end
                        if not pr.triedMid then enterMidCorridor()
                        else pr.atkPhase="blue_fallback";pr.idx=0 end
                        return
                    end
                    local idx=pr.idx
                    pr.idx=idx+1
                    local relaxed=(idx>=math.floor(totalRed/2))
                    local radIdx=math.floor(idx/nAng)+1
                    local angIdx=(idx%nAng)+1
                    local rCm=crossRiverRedRadii[radIdx] or 13200
                    local angRad=math.rad(crossRiverRedAnglesDeg[angIdx] or 10)
                    local sideSign=(flankSign==-1) and -1 or 1
                    -- Basis: lat = flank side (sideSign*c), fwd = across river into shallow Red Zone (-a)
                    local dirX=math.cos(angRad)*(sideSign*cx)+math.sin(angRad)*(-ax)
                    local dirY=math.cos(angRad)*(sideSign*cy)+math.sin(angRad)*(-ay)
                    local px,py=goalDry.X+dirX*rCm,goalDry.Y+dirY*rCm
                    local cand2d=v3(px,py,0)
                    local dTarget=dist(cand2d,target.at)
                    local dGoal=dist(cand2d,goalDry)
                    -- Hard cap red-zone depth past strongpoint center (<=85m): NEVER spawn deep behind enemy lines!
                    local redDepthPastTarget=tProj-(px*ax+py*ay)
                    -- Strictly inside playable bounds & 115m..165m shallow flank arc from strongpoint!
                    if not isSafePlayableGRPos(b,team,px,py,2000) then
                        pr.oobFail=(pr.oobFail or 0)+1
                        pr.zoneFail=(pr.zoneFail or 0)+1
                    elseif redDepthPastTarget>8500 or dTarget<11500 or dTarget>16500 or dGoal<11200 then
                        pr.zoneFail=(pr.zoneFail or 0)+1
                    elseif not flankClearOfEnemy(b,team,px,py,3000) then
                        pr.zoneFail=(pr.zoneFail or 0)+1
                    else
                        local p,siteWhy=sysSite(b,ctx,px,py,relaxed,true,false,team,false)
                        if not p then
                            pr.siteFail=(pr.siteFail or 0)+1
                            if siteWhy=="water" then pr.waterFail=(pr.waterFail or 0)+1
                            elseif siteWhy=="oob" then pr.oobFail=(pr.oobFail or 0)+1 end
                        elseif isSegmentWaterBlockedLua(b,ctx,p,goalDry) then
                            pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                        else
                            if submitCandidate(p,goalDry,relaxed,"cross_river_red"," crossRiverRedZone=true",{crossRiver=true}) then
                                return
                            end
                        end
                    end
                elseif phase=="mid_corridor" then
                    local sideSign=(flankSign==-1) and -1 or 1
                    local lats={0,sideSign*4500,-sideSign*4500,sideSign*9000,sideSign*13500,-sideSign*9000,
                        sideSign*18000,-sideSign*13500,sideSign*22500,-sideSign*18000,sideSign*27000,-sideSign*22500}
                    local depths={0,2600,5200}
                    local nLat=#lats
                    local totalMid=nLat*#depths
                    if pr.idx>=totalMid then
                        if pr.fallbackMidCand then
                            local fb=pr.fallbackMidCand;pr.fallbackMidCand=nil
                            if finalizeCandidate(fb,fb.res) then return end
                        end
                        if not pr.triedRed and not forbidRedZoneAtk and slotTag~="atk3" and not siblingHasCrossRiver() then
                            enterCrossRiverRed()
                        else
                            pr.atkPhase="blue_fallback";pr.idx=0
                        end
                        return
                    end
                    local idx=pr.idx
                    pr.idx=idx+1
                    local relaxed=(idx>=math.floor(totalMid/2))
                    local depIdx=math.floor(idx/nLat)+1
                    local latIdx=(idx%nLat)+1
                    local baseProj=math.max((borderProj or (tProj+18000))+2200,minLongProj or -1e9)
                    local depth=depths[depIdx] or 0
                    local lat=lats[latIdx] or 0
                    local pProj=baseProj+depth
                    local pCross=tCross+lat
                    local px,py=pProj*ax+pCross*cx,pProj*ay+pCross*cy
                    local validZone=isSafePlayableGRPos(b,team,px,py,2000)
                    if not validZone then
                        pr.oobFail=(pr.oobFail or 0)+1
                    else
                        if minFriendlyProj and dist(v3(px,py,0),target.at)<minFriendlyProj then validZone=false end
                        if validZone and minLongProj and (px*ax+py*ay)<minLongProj then validZone=false end
                    end
                    if not validZone then
                        pr.zoneFail=(pr.zoneFail or 0)+1
                    else
                        local p,siteWhy=sysSite(b,ctx,px,py,relaxed,true,false,team,false)
                        if not p then
                            pr.siteFail=(pr.siteFail or 0)+1
                            if siteWhy=="water" then pr.waterFail=(pr.waterFail or 0)+1
                            elseif siteWhy=="oob" then pr.oobFail=(pr.oobFail or 0)+1 end
                        else
                            local luaBlk=isSegmentWaterBlockedLua(b,ctx,p,goalDry)
                            if not luaBlk then
                                if submitCandidate(p,goalDry,relaxed,"mid_dry"," midLaneCorridor=true",{midCorridor=true}) then
                                    return
                                end
                            elseif relaxed then
                                -- In Phase-2 relaxed bridge-corridor pass, query C++ NavMesh connectivity to accept true bridge approaches!
                                if submitCandidate(p,goalDry,true,"mid_bridge"," midLaneBridge=true",{midCorridor=true}) then
                                    return
                                end
                            else
                                pr.waterBlockFail=(pr.waterBlockFail or 0)+1
                            end
                        end
                    end
                end
                if b.queries>=28 then break end
            end
            return
        end
        -- 4. STANDARD NON-WATER-SPLIT DEFENSE GR (def / atk_cap) & REAR DEFENSE GR (def_rear / def_rear_l / def_rear_r)
        local totalProbes=isBlackCircle and 96 or 48
        for _=1,4 do
            local idx=pr.idx
            if isBlackCircle and idx==48 then
                -- Before entering Phase-2 relaxed terrain placement, check if a dry nearby friendly Garrison (<=95m) blocked Phase-1 via spacing
                if adoptExistingDefGR(b,team,target,slotKey,slotTag,9500,now) then return end
            end
            pr.idx=(idx+1)%totalProbes
            local px,py
            local relaxed=false
            if isBlackCircle then
                if idx<48 then
                    -- Phase 1 (0..47): strict spiral strictly inside the Strongpoint black circle
                    -- (inward-biased center when the strongpoint sits near a map edge!)
                    local maxR=math.max(1800,math.min(6000,(target.rad or 3000)*0.8))
                    local ang=idx*2.39996323
                    local rad=math.min(maxR,500+math.floor(idx/4)*350)
                    local baseX,baseY=target.at.X,target.at.Y
                    if not isSafePlayableGRPos(b,team,baseX,baseY,2800) then baseX,baseY=anchor.X,anchor.Y end
                    px=baseX+math.cos(ang)*rad
                    py=baseY+math.sin(ang)*rad
                else
                    -- Phase 2 (48..95): relaxed terrain fallback expanding around inward/HQ-biased rim (strictly inside playable bounds!)
                    relaxed=true
                    local j=idx-48
                    local ang=j*2.39996323
                    local rad=800+math.floor(j/3)*380
                    px=anchor.X+math.cos(ang)*rad
                    py=anchor.Y+math.sin(ang)*rad
                end
            else
                -- Rear defense GR (def_rear / def_rear_l / def_rear_r):
                -- Primary 25 probes: 50-70m behind black circle rim (depth 0..20m), lateral 0..+-28m
                -- Fallback 23 probes: wider lateral +-40..70m and depth -5m..+45m, always inside Blue Zone & outside black circle
                if idx>=25 then relaxed=true end
                local depth,lat
                if idx<25 then
                    local row=math.floor(idx/5)
                    local col=idx%5
                    local latOffs=isRemBridge and {0,900,-900,1800,-1800} or {0,1400,-1400,2800,-2800}
                    depth=row*(isRemBridge and 900 or 500)
                    lat=latOffs[col+1]
                else
                    local j=idx-25
                    local row=math.floor(j/6)
                    local col=j%6
                    local depOffs=isRemBridge and {1500,3200,5000,7200} or {-500,2500,3800,5000}
                    local latOffs=isRemBridge and {0,1400,-1400,2600,-2600,3600} or {4000,-4000,5600,-5600,7200,-7200}
                    depth=depOffs[(row%4)+1]
                    lat=latOffs[col+1]
                end
                px=anchor.X+ax*depth+cx*lat
                py=anchor.Y+ay*depth+cy*lat
            end
            -- Strictly reject probes outside safe playable bounds (NEVER clamp onto the map border!)
            local edgeMargin=isBlackCircle and 1500 or 2000
            local validZone=isSafePlayableGRPos(b,team,px,py,edgeMargin)
            if not validZone then
                pr.oobFail=(pr.oobFail or 0)+1
            elseif isRearDef then
                local pProj=px*ax+py*ay
                if minFriendlyProj and pProj<minFriendlyProj then validZone=false end
                if validZone and dist(v3(px,py,0),target.at)<rearRim+1500 then validZone=false end
            elseif isBlackCircle and relaxed then
                -- Keep Phase-2 relaxed [def] on defender's side (never push enemy-ward outside the black circle)
                local pProj=px*ax+py*ay
                local enemyLim=math.max(2200,(target.rad or 3000)*0.8)
                if pProj<tProj-enemyLim then validZone=false end
            end
            local p,siteWhy
            if validZone then p,siteWhy=sysSite(b,ctx,px,py,relaxed,not isBlackCircle,isRemBridge,team,isBlackCircle) end
            if not validZone then
                pr.zoneFail=(pr.zoneFail or 0)+1
            elseif not p then
                pr.siteFail=(pr.siteFail or 0)+1
                if siteWhy=="water" then pr.waterFail=(pr.waterFail or 0)+1
                elseif siteWhy=="oob" then pr.oobFail=(pr.oobFail or 0)+1
                elseif siteWhy=="floor" then pr.floorFail=(pr.floorFail or 0)+1
                elseif siteWhy=="room" then pr.roomFail=(pr.roomFail or 0)+1
                elseif siteWhy=="spacing" then pr.spacingFail=(pr.spacingFail or 0)+1
                elseif siteWhy=="exit" then pr.exitFail=(pr.exitFail or 0)+1 end
            elseif submitCandidate(p,isBlackCircle and p or goalDry,relaxed,isBlackCircle and "def" or "def_rear",nil,nil) then
                return
            end
            if pr.idx==0 then
                pr.sweeps=(pr.sweeps or 0)+1
                if not pr.failLogged then
                    pr.failLogged=true
                    botFixLog(("SystemGR FAIL [%s] team=%d flag=%s reason=probe%d_exhausted zone=%d oob=%d site=%d(w=%d,f=%d,r=%d,sp=%d,ex=%d) spawn=%d anchor=%.0f,%.0f"):format(
                        tostring(slotTag),team,tostring(target.key),totalProbes,pr.zoneFail or 0,pr.oobFail or 0,pr.siteFail or 0,
                        pr.waterFail or 0,pr.floorFail or 0,pr.roomFail or 0,pr.spacingFail or 0,pr.exitFail or 0,
                        pr.spawnFail or 0,anchor.X,anchor.Y))
                end
            end
            if b.queries>=28 then break end
        end
    end
    local flankAngDegs={90,80,100,72,108,65,115}
    local flankRadii={17500,16000,19000,15000,20000}
    local flankReqPath
    local function readFlankGrReq()
        if not io or not io.open then return nil end
        if not flankReqPath then
            local d=findBotFixDir()
            if d then flankReqPath=d.."flank_gr_req.txt" end
        end
        local f
        if flankReqPath then
            f=io.open(flankReqPath,"r")
        else
            for _,p in ipairs(botFixFileCandidates("flank_gr_req.txt")) do
                f=io.open(p,"r")
                if f then flankReqPath=p;break end
            end
        end
        if not f then return nil end
        local line=f:read("*l")
        f:close()
        if not line or line=="" then return nil end
        line=line:gsub("^\239\187\191","")
        local parts={}
        for tok in (line.."|"):gmatch("([^|\r\n]*)|") do parts[#parts+1]=tok end
        local seq,team,secKey,sign=tonumber(parts[1]),tonumber(parts[2]),tonumber(parts[3]),tonumber(parts[4])
        local gx,gy,gz,ax,ay=tonumber(parts[5]),tonumber(parts[6]),tonumber(parts[7]),tonumber(parts[8]),tonumber(parts[9])
        if not seq or seq<1 or (team~=1 and team~=2) or not secKey or (sign~=-1 and sign~=1)
            or not gx or not gy or not gz or not ax or not ay then
            return nil
        end
        local mode=parts[10]
        local customPos
        if mode=="infil" then
            local ix,iy,iz=tonumber(parts[11]),tonumber(parts[12]),tonumber(parts[13])
            if ix and iy and iz then customPos=v3(ix,iy,iz) end
        end
        return {seq=seq,team=team,sectorKey=secKey,flankSign=sign,goal=v3(gx,gy,gz),appX=ax,appY=ay,mode=mode,customPos=customPos}
    end
    local function tickFlankGR(b,ctx,isOff,atkByTeam,now)
        -- Supports BOTH Offensive stalemate flank GRs AND Offensive/Warfare Infiltration Squad flank GRs (Left & Right)!
        if not b.opt or b.opt.OffFlankGR~=1 then
            b.flankGrJob=nil
            return
        end
        if now>=(b.flankReqPollAt or 0) then
            b.flankReqPollAt=now+0.5
            local req=readFlankGrReq()
            if req then
                local isInfil=(req.mode=="infil" and req.customPos~=nil)
                if not isInfil and not isOff then
                    -- Stalemate timer flank GR remains Offensive-only; Infiltration flank GR works in BOTH modes!
                else
                    local sig=("%d:%d:%d:%d:%s:%.0f:%.0f"):format(req.seq,req.team,req.sectorKey,req.flankSign,tostring(req.mode or ""),req.goal.X,req.goal.Y)
                    if sig~=b.flankGrSeenSig then
                        local atk=atkByTeam[req.team]
                        if atk and atk.key==req.sectorKey then
                            b.flankGrSeenSig=sig
                            if isRemagenBridgeSector(b,atk) then
                                botFixLog(("SystemGR [atk_flank] skipped on Remagen bridge sector team=%d flag=%s (bridge-line enforced)"):format(
                                    req.team,tostring(atk.key)))
                            else
                            local slotTag=(req.flankSign<0) and "atk_flank_l" or "atk_flank_r"
                            local slotKey=req.team..":"..tostring(atk.key)..":"..slotTag
                            local existing=b.sysGRs and b.sysGRs[slotKey]
                            if existing and not existing.dismantled and liveObj(b,existing.actor) and id(existing.actor)==existing.key then
                                botFixLog(("SystemGR [%s] req seq=%d skipped (already live) team=%d flag=%s"):format(
                                    slotTag,req.seq,req.team,tostring(atk.key)))
                            else
                                local alen=math.sqrt(req.appX*req.appX+req.appY*req.appY)
                                local baseAng=(alen>0.001) and math.atan(req.appY/alen,req.appX/alen) or 0
                                b.flankGrJob={
                                    seq=req.seq,team=req.team,target=atk,sectorKey=req.sectorKey,
                                    flankSign=req.flankSign,slotTag=slotTag,slotKey=slotKey,
                                    goal=req.goal,baseAng=baseAng,isInfil=isInfil,customPos=req.customPos,
                                    idx=0,enemyFails=0,oobFails=0,siteFails=0,spawnFails=0
                                }
                                botFixLog(("SystemGR [%s] accepted req seq=%d mode=%s team=%d flag=%s sign=%d goal=%.0f,%.0f"):format(
                                    slotTag,req.seq,isInfil and "infil" or "stalemate",req.team,tostring(atk.key),req.flankSign,req.goal.X,req.goal.Y))
                            end
                            end
                        elseif atk then
                            b.flankGrSeenSig=sig
                        end
                    end
                end
            end
        end
        local job=b.flankGrJob
        if not job then return end
        local atk=atkByTeam[job.team]
        if not atk or atk.key~=job.sectorKey then
            b.flankGrJob=nil
            return
        end
        local slotTag=job.slotTag or "atk_flank"
        local slotKey=job.slotKey or (job.team..":"..tostring(atk.key)..":"..slotTag)
        local existing=b.sysGRs and b.sysGRs[slotKey]
        if existing and not existing.dismantled and liveObj(b,existing.actor) and id(existing.actor)==existing.key then
            b.flankGrJob=nil
            return
        end
        local infilProbes=job.isInfil and 24 or 0
        local nAng,nRad=#flankAngDegs,#flankRadii
        local phaseSize=nAng*nRad
        local totalProbes=infilProbes+phaseSize*2
        local probesThisTick=0
        while job.idx<totalProbes and probesThisTick<4 and b.queries<28 do
            local idx=job.idx
            job.idx=idx+1
            probesThisTick=probesThisTick+1
            local px,py,relaxed,minEnemyD
            if idx<infilProbes and job.customPos then
                -- Phase 0 (Infiltration Squad exact site): tight 0..45m spiral right around the infiltrated squad!
                relaxed=(idx>=12)
                minEnemyD=2500
                local rCm=(idx==0) and 0 or (600+math.floor(idx/4)*950)
                local ang=idx*2.39996323
                px=job.customPos.X+math.cos(ang)*rCm
                py=job.customPos.Y+math.sin(ang)*rCm
            else
                local j=idx-infilProbes
                relaxed=(j>=phaseSize)
                minEnemyD=job.isInfil and 2500 or 3000
                local k=j%phaseSize
                local radIdx=math.floor(k/nAng)+1
                local angIdx=(k%nAng)+1
                local sideSign=job.flankSign
                -- On edge strongpoints where the requested flank lies outside the playable map, flip INWARD immediately!
                if (job.oobFails or 0)>=8 or (relaxed and not job.isInfil and ((job.oobFails or 0)+(job.enemyFails or 0))>=25) then
                    sideSign=-job.flankSign
                end
                local rCm=flankRadii[radIdx]
                local ang=job.baseAng+sideSign*math.rad(flankAngDegs[angIdx])
                px=job.goal.X+math.cos(ang)*rCm
                py=job.goal.Y+math.sin(ang)*rCm
            end
            -- Strictly reject out-of-bounds flank probes (NEVER clamp onto map edge!)
            if not isSafePlayableGRPos(b,job.team,px,py,2000) then
                job.oobFails=(job.oobFails or 0)+1
            else
                local clearE=flankClearOfEnemy(b,job.team,px,py,minEnemyD)
                if not clearE then
                    job.enemyFails=(job.enemyFails or 0)+1
                else
                    local p=sysSite(b,ctx,px,py,relaxed,true,false,job.team,false)
                    if not p then
                        job.siteFails=(job.siteFails or 0)+1
                    elseif spawnSysGR(b,job.team,atk,p,now,slotKey,slotTag,relaxed) then
                        b.flankGrJob=nil
                        b.directorDue=0
                        return
                    else
                        job.spawnFails=(job.spawnFails or 0)+1
                    end
                end
            end
        end
        if job.idx>=totalProbes then
            botFixLog(("SystemGR FAIL [%s] seq=%d team=%d flag=%s sign=%d exhausted=%d oob=%d enemyLock=%d site=%d spawn=%d"):format(
                slotTag,job.seq,job.team,tostring(job.sectorKey),job.flankSign,totalProbes,
                job.oobFails or 0,job.enemyFails or 0,job.siteFails or 0,job.spawnFails or 0))
            b.flankGrJob=nil
        end
    end
    local function computeMidPoint(b,bases,team)
        local st=b.state
        if not obj(st) then return nil end
        local rowByKey={}
        local rowKeySet={}
        for _,s in ipairs(b.rows or {}) do
            local rk=(s.row~=nil) and s.row or s.order
            if rk~=nil then
                rowByKey[rk]=s
                rowKeySet[rk]=true
            end
        end
        local groupsAll={}
        local groupsInRows={}
        local a=st.m_sectors
        for i=1,nitems(a,128) do
            local s=a[i]
            local hasB=read(function() local bs=s.CaptureBoosters; return nitems(bs,16)>0 end,false)
            local isHQ=(s.SectorIndex==st.AxisHQSectorIndex or s.SectorIndex==st.AlliedHQSectorIndex)
            if not isHQ or hasB or s.bCanBeCapturedByAxisTeam or s.bCanBeCapturedByAlliedTeam then
                local xy=s.WorldLocation2D
                if xy and type(xy.X)=="number" and type(xy.Y)=="number" then
                    local rk=sectorRowKey(s)
                    local entry={row=rk,ord=s.Order or 0,x=xy.X,y=xy.Y,owner=s.OwningTeam,inPlay=s.bInPlay==true,key=s.SectorIndex}
                    local g=groupsAll[rk]
                    if not g then g={};groupsAll[rk]=g end
                    g[#g+1]=entry
                    if rowKeySet[rk] then
                        local gr=groupsInRows[rk]
                        if not gr then gr={};groupsInRows[rk]=gr end
                        gr[#gr+1]=entry
                    end
                end
            end
        end
        local nRowKeys=0
        for _ in pairs(groupsInRows) do nRowKeys=nRowKeys+1 end
        local groups=(nRowKeys>=3) and groupsInRows or groupsAll
        local rows={}
        for rk in pairs(groups) do rows[#rows+1]=rk end
        table.sort(rows)
        if #rows==0 then return nil end
        local midRow=rows[math.ceil(#rows/2)]
        local midGroup=groups[midRow]
        if not midGroup or #midGroup==0 then return nil end
        local ownHQ=hqCenter(bases,team)
        local oppHQ=hqCenter(bases,3-team)
        local dx,dy
        if ownHQ and oppHQ then
            dx,dy=ownHQ.X-oppHQ.X,ownHQ.Y-oppHQ.Y
        elseif #rows>=2 then
            local function bandAvg(g)
                local sx,sy=0,0
                for _,e in ipairs(g) do sx=sx+e.x;sy=sy+e.y end
                return sx/#g,sy/#g
            end
            local x1,y1=bandAvg(groups[rows[1]])
            local x2,y2=bandAvg(groups[rows[#rows]])
            dx,dy=x2-x1,y2-y1
            if ownHQ then
                local d1=(ownHQ.X-x1)^2+(ownHQ.Y-y1)^2
                local d2=(ownHQ.X-x2)^2+(ownHQ.Y-y2)^2
                if d1<d2 then dx,dy=-dx,-dy end
            end
        else
            dx,dy=1,0
        end
        local isVertical=math.abs(dy)>=math.abs(dx)
        local ax,ay,cx,cy
        if isVertical then
            ax,ay=0,(dy>=0 and 1 or -1)
            cx,cy=1,0
        else
            ax,ay=(dx>=0 and 1 or -1),0
            cx,cy=0,1
        end
        table.sort(midGroup,function(u,w) return (u.x*cx+u.y*cy)<(w.x*cx+w.y*cy) end)
        local midX,midY,midSec
        if #midGroup%2==1 then
            midSec=midGroup[math.ceil(#midGroup/2)]
            midX,midY=midSec.x,midSec.y
        else
            local a1=midGroup[#midGroup/2]
            local a2=midGroup[#midGroup/2+1]
            midSec=a1
            midX,midY=(a1.x+a2.x)*0.5,(a1.y+a2.y)*0.5
        end
        local rowSP=rowByKey[midRow]
        local owned
        if rowSP then
            owned=(rowSP.team==team)
            if owned and midSec and midSec.owner==3-team then
                owned=false
            end
        else
            local anyOwned,anyEnemy=false,false
            for _,e in ipairs(midGroup) do
                if e.owner==team then anyOwned=true
                elseif e.owner==3-team then anyEnemy=true end
            end
            if midSec and midSec.owner==3-team then
                owned=false
            elseif midSec and midSec.owner==team then
                owned=true
            else
                owned=anyOwned and not anyEnemy
            end
        end
        local curSum=0
        for _,e in ipairs(midGroup) do curSum=curSum+(e.x*ax+e.y*ay) end
        local curCenter=curSum/#midGroup
        local bestOppGap=math.huge
        local oppCenter
        for rk,g in pairs(groups) do
            if rk~=midRow and #g>0 then
                local sSum=0
                for _,e in ipairs(g) do sSum=sSum+(e.x*ax+e.y*ay) end
                local c=sSum/#g
                local gap=curCenter-c
                if gap>8000 and gap<bestOppGap then
                    bestOppGap=gap;oppCenter=c
                end
            end
        end
        local stripW=read(function()
            local meta=b.state and b.state.CachedMapMeta
            if not obj(meta) then return nil end
            local v=isVertical and meta:GetSectorHeight() or meta:GetSectorWidth()
            return (type(v)=="number" and v>10000 and v<100000) and v or nil
        end)
        local frontBorderProj=oppCenter and ((curCenter+oppCenter)*0.5) or (curCenter-(stripW or 39680)*0.5)
        return {at=v3(midX,midY,0),order=midRow,owned=owned==true,ax=ax,ay=ay,cx=cx,cy=cy,frontBorderProj=frontBorderProj}
    end
    local function ensureDefMidGR(b,ctx,bases,team,midInfo,now)
        if not midInfo or not midInfo.owned then return end
        local slotKey=team..":mid:def_mid"
        if b.sysGRs[slotKey] then return end
        -- Wait if a defending strongpoint within 100m of the midpoint is still spawning its own "def" GR
        for _,s in ipairs(b.rows or {}) do
            if s.team==team and s.at and dist(s.at,midInfo.at)<10000 then
                if not b.sysGRs[team..":"..tostring(s.key)..":def"] then return end
            end
        end
        -- Skip if ANY friendly Garrison already covers within 100m of the geographic midpoint
        local sp=liveObj(b,b.state) and read(function() return b.state.RegisteredSpawns end) or nil
        if sp then
            local nSp=read(function() return nitems(sp,512) end,0)
            for i=1,nSp do
                local a=read(function() return sp[i] end)
                if liveObj(b,a) and kind(a,"/Script/HLL.Garrison") and read(function() return a.m_OwningTeam end,0)==team then
                    local at=loc(a)
                    if at and dist(at,midInfo.at)<10000 then return end
                end
            end
        end
        for _,sr in pairs(b.sysGRs or {}) do
            if sr and sr.team==team and sr.at and dist(sr.at,midInfo.at)<10000 then return end
        end
        if b.queries>=24 then return end
        local pr=b.sysProbe[slotKey]
        if not pr then
            pr={idx=0,sweeps=0,zoneFail=0,siteFail=0,spawnFail=0,clamped=0,failLogged=false}
            b.sysProbe[slotKey]=pr
        end
        local totalProbes=96
        local target={key="mid",at=midInfo.at,rad=3000}
        local minProj=midInfo.frontBorderProj+2000
        for _=1,4 do
            local idx=pr.idx
            pr.idx=(idx+1)%totalProbes
            local relaxed=(idx>=48)
            local px,py
            if not relaxed then
                local rad=(idx==0) and 0 or (400+math.floor(idx/4)*450)
                local ang=idx*2.39996323
                px=midInfo.at.X+math.cos(ang)*rad
                py=midInfo.at.Y+math.sin(ang)*rad
            else
                local j=idx-48
                local rad=600+math.floor(j/3)*500
                local ang=j*2.39996323
                px=midInfo.at.X+math.cos(ang)*rad
                py=midInfo.at.Y+math.sin(ang)*rad
            end
            local validZone=isSafePlayableGRPos(b,team,px,py,2000) and ((px*midInfo.ax+py*midInfo.ay)>=minProj)
            local p
            if validZone then p=sysSite(b,ctx,px,py,relaxed,false,false,team,false) end
            if not validZone then
                pr.zoneFail=(pr.zoneFail or 0)+1
            elseif not p then
                pr.siteFail=(pr.siteFail or 0)+1
            elseif spawnSysGR(b,team,target,p,now,slotKey,"def_mid",relaxed) then
                if b.sysGRs[slotKey] then b.sysGRs[slotKey].midOrder=midInfo.order end
                break
            else
                pr.spawnFail=(pr.spawnFail or 0)+1
            end
            if pr.idx==0 then
                pr.sweeps=(pr.sweeps or 0)+1
                if not pr.failLogged then
                    pr.failLogged=true
                    botFixLog(("SystemGR FAIL [def_mid] team=%d midOrd=%s exhausted=%d zone=%d site=%d spawn=%d at=%.0f,%.0f"):format(
                        team,tostring(midInfo.order),totalProbes,pr.zoneFail or 0,pr.siteFail or 0,pr.spawnFail or 0,midInfo.at.X,midInfo.at.Y))
                end
            end
            if b.queries>=28 then break end
        end
    end
    local defGrRespawnReqPath
    local function readDefGrRespawnReq()
        if not io or not io.open then return nil end
        if not defGrRespawnReqPath then
            local d=findBotFixDir()
            if d then defGrRespawnReqPath=d.."def_gr_respawn_req.txt" end
        end
        local f
        if defGrRespawnReqPath then
            f=io.open(defGrRespawnReqPath,"r")
        else
            for _,p in ipairs(botFixFileCandidates("def_gr_respawn_req.txt")) do
                f=io.open(p,"r")
                if f then defGrRespawnReqPath=p;break end
            end
        end
        if not f then return nil end
        local line=f:read("*l")
        f:close()
        if not line or line=="" then return nil end
        line=line:gsub("^\239\187\191","")
        local seqS,teamS,secS,gxS,gyS,gzS=line:match(
            "^%s*(%d+)|(%d+)|([%+%-]?%d+)|([^|]+)|([^|]+)|([^|\r\n]+)")
        local seq,team,secKey=tonumber(seqS),tonumber(teamS),tonumber(secS)
        local gx,gy,gz=tonumber(gxS),tonumber(gyS),tonumber(gzS)
        if not seq or seq<1 or (team~=1 and team~=2) or not secKey or not gx or not gy or not gz then
            return nil
        end
        return {seq=seq,team=team,sectorKey=secKey,goal=v3(gx,gy,gz)}
    end
    local function hasFriendlyGarrisonNear(b,team,pos,maxDist)
        local sp=liveObj(b,b.state) and read(function() return b.state.RegisteredSpawns end) or nil
        if not sp then return false end
        local nSp=read(function() return nitems(sp,512) end,0)
        for i=1,nSp do
            local a=read(function() return sp[i] end)
            if liveObj(b,a) and kind(a,"/Script/HLL.Garrison") and read(function() return a.m_OwningTeam end,0)==team then
                local at=loc(a)
                if at and dist(at,pos)<=maxDist then return true end
            end
        end
        return false
    end
    local function tickDefGrRespawn(b,ctx,bases,now)
        if not b.opt or b.opt.DefSpGrRespawn~=1 then return end
        if now<(b.defGrRespawnPollAt or 0) then return end
        b.defGrRespawnPollAt=now+0.5
        local req=readDefGrRespawnReq()
        if not req then return end
        local sig=("%d:%d:%d"):format(req.seq,req.team,req.sectorKey)
        if sig==b.defGrRespawnSeenSig then return end
        b.defGrRespawnSeenSig=sig
        local target
        for _,s in ipairs(b.rows or {}) do
            if s.key==req.sectorKey and s.team==req.team then
                target=s
                break
            end
        end
        if not target then return end
        if hasFriendlyGarrisonNear(b,req.team,target.at,4500) then
            botFixLog(("SystemGR [def] auto-rebuild req seq=%d skipped (friendly GR already near) team=%d flag=%s"):format(
                req.seq,req.team,tostring(target.key)))
            return
        end
        local slotKey=req.team..":"..tostring(target.key)..":def"
        b.sysGRs[slotKey]=nil
        if b.sysProbe then b.sysProbe[slotKey]=nil end
        if b.sysNoAnchor then b.sysNoAnchor[slotKey]=nil end
        botFixLog(("SystemGR [def] auto-rebuild triggered seq=%d team=%d flag=%s"):format(
            req.seq,req.team,tostring(target.key)))
        ensureSysGR(b,ctx,bases,req.team,target,"def",0,now)
    end
    -- Permanent Remagen Ludendorff Bridge Railway Bridgehead Garrisons:
    -- Placed directly ON TOP OF THE RAILWAY TRACKS at both ends of Ludendorff Bridge (Z ≈ +1150..+1350,
    -- tracing below the overhead steel bridge arches so GRs NEVER drop 10m below onto the riverbank!).
    -- NEVER despawned on sector capture/flip and NEVER dismantled by enemy proximity ("就算点掉了那个 GR 都不掉")!
    local function isRemagenMapAny(b)
        local m=tostring((b and b.map) or ""):lower()
        return m:find("remagen",1,true)~=nil or m:find("rem_l_",1,true)~=nil or m:find("rem_s_",1,true)~=nil
    end
    local function remagenRailFloor(b,ctx,x,y,startZ,minZ,maxZ)
        local topZ=startZ or 1850
        for layer=1,5 do
            local hit={}
            b.queries=b.queries+1
            if not b.sys:LineTraceSingle(ctx,v3(x,y,topZ),v3(x,y,(minZ or 850)-200),b.traceChannel or 0,false,{},0,hit,true,clearColor,clearColor,0) then
                return nil,nil
            end
            local pos=vec(hit.ImpactPoint) or vec(hit.Location)
            local normal=vec(hit.ImpactNormal)
            if not pos or not normal then return nil,nil end
            local part=resolve(hit.Component)
            local actor=resolve(hit.Actor) or (part and read(function() return part:GetOwner() end))
            if pos.Z>=(minZ or 850) and pos.Z<=(maxZ or 1650) and normal.Z>=0.72 then
                local bad=isBadOrRoofSurface(b,ctx,pos,actor,part,true,true)
                if not bad and not isPointUnderwater(b,ctx,pos) then
                    return pos,short(actor)
                end
            end
            topZ=pos.Z-38
            if topZ<(minZ or 850) then break end
        end
        return nil,nil
    end
    local function findRemagenRailSpot(b,ctx,centerX,yStart,yEnd,yStep,bridgeZ,minSpacingFrom)
        local xOffs={0,260,-260,520,-520,780,-780,1040,-1040}
        local zPasses={
            {startZ=bridgeZ+580, minZ=bridgeZ-320, maxZ=bridgeZ+380}, -- Pass 1: exact elevated railway bridge deck (Z≈940..1640)
            {startZ=bridgeZ+580, minZ=bridgeZ-680, maxZ=bridgeZ+480}, -- Pass 2: elevated railway embankment (Z≈580..1740)
            {startZ=bridgeZ+580, minZ=-260,        maxZ=bridgeZ+600}, -- Pass 3: lower bridge approach road fallback
        }
        local sp=liveObj(b,b.state) and read(function() return b.state.RegisteredSpawns end) or nil
        local nSp=sp and read(function() return nitems(sp,512) end,0) or 0
        for _,zp in ipairs(zPasses) do
            local y=yStart
            while (yStep<0 and y>=yEnd) or (yStep>0 and y<=yEnd) do
                for _,xo in ipairs(xOffs) do
                    if b.queries>=72 then return nil,nil end
                    local x=centerX+xo
                    local p,surf=remagenRailFloor(b,ctx,x,y,zp.startZ,zp.minZ,zp.maxZ)
                    if p then
                        local okGap=true
                        if minSpacingFrom and dist(p,minSpacingFrom)<4800 then okGap=false end
                        if okGap and sp then
                            for i=1,nSp do
                                local a=read(function() return sp[i] end)
                                if liveObj(b,a) and kind(a,"/Script/HLL.Garrison") then
                                    local at=loc(a)
                                    if at and dist(p,at)<4200 then okGap=false; break end
                                end
                            end
                        end
                        if okGap and sysRoom(b,ctx,p,88) then
                            -- Verify continuous walkable railway corridor along +-Y (bridge axis)
                            local pN=remagenRailFloor(b,ctx,p.X,p.Y-260,p.Z+260,p.Z-150,p.Z+150)
                            local pS=remagenRailFloor(b,ctx,p.X,p.Y+260,p.Z+260,p.Z-150,p.Z+150)
                            if pN and pS and math.abs(pN.Z-p.Z)<=115 and math.abs(pS.Z-p.Z)<=115 then
                                p._surf=surf
                                return p,surf
                            end
                        end
                    end
                end
                y=y+yStep
            end
        end
        return nil,nil
    end
    local function ensureRemagenPermanentRailGRs(b,ctx,bases,now)
        if not isRemagenMapAny(b) then return end
        b.remagenPermPos=b.remagenPermPos or {}
        local bridgePos=v3(3032,7,1261)
        local bridgeKey="rem_rail"
        for _,s in ipairs(b.rows or {}) do
            if (s.order or -1)==2 and s.at then
                bridgePos=s.at
                bridgeKey=s.key or "rem_rail"
                break
            end
        end
        local railCenterX=bridgePos.X+300 -- ~3332: exact center of double railway tracks on Ludendorff Bridge!
        local slots={
            -- Team 1 (GER): North end of Ludendorff Bridge railway tracks (just outside 40m black circle -> ~82..215m)
            {team=1, slotKey="1:rem_rail:bridge_n", tag="rem_rail_n", yStart=bridgePos.Y-8200,  yEnd=bridgePos.Y-21500, yStep=-950},
            -- Team 2 (US):  South end of Ludendorff Bridge railway tracks (just outside 40m black circle -> ~82..215m)
            {team=2, slotKey="2:rem_rail:bridge_s", tag="rem_rail_s", yStart=bridgePos.Y+8200,  yEnd=bridgePos.Y+21500, yStep= 950},
        }
        for _,spec in ipairs(slots) do
            local existing=b.sysGRs[spec.slotKey]
            local alive=existing and liveObj(b,existing.actor) and id(existing.actor)==existing.key
            if alive then
                existing.remagenPermRail=true
                existing.dismantled=false
                read(function()
                    if existing.actor.DamageFilterType~=4 then existing.actor.DamageFilterType=4 end
                    if existing.actor.WaveIntervalSeconds~=2.0 then existing.actor.WaveIntervalSeconds=2.0 end
                    pcall(function() existing.actor.bCanBeRemovedByCommander=false end)
                end)
            else
                -- Either initial match start OR HLL's native sector-flip code wiped the GR ->
                -- IMMEDIATELY spawn/restore it right on the railway tracks so it NEVER stays gone!
                local cached=b.remagenPermPos[spec.slotKey]
                local p,surf
                if cached then
                    p=v3(cached.X,cached.Y,cached.Z)
                    surf=cached._surf or "cached_rail"
                    p._surf=surf
                else
                    p,surf=findRemagenRailSpot(b,ctx,railCenterX,spec.yStart,spec.yEnd,spec.yStep,bridgePos.Z,nil)
                    if p then
                        b.remagenPermPos[spec.slotKey]={X=p.X,Y=p.Y,Z=p.Z,_surf=surf}
                    end
                end
                if p then
                    local fakeTarget={key=bridgeKey,at=bridgePos,rad=4000,order=2}
                    local wasRestore=(cached~=nil)
                    if spawnSysGR(b,spec.team,fakeTarget,p,now,spec.slotKey,spec.tag,false," remagenPermRail=true"..(wasRestore and " restoredAfterCap=true" or ""),nil) then
                        local sr=b.sysGRs[spec.slotKey]
                        if sr then
                            sr.remagenPermRail=true
                            sr.dismantled=false
                            botFixLog(("[REMAGEN-RAIL-GR] %s permanent railway bridgehead GR [%s] team=%d at=%.0f,%.0f,%.0f dist=%.0fm surf=%s (survives sector flips!)"):format(
                                wasRestore and "Restored" or "Spawned",spec.tag,spec.team,sr.at.X,sr.at.Y,sr.at.Z,dist(sr.at,bridgePos)/100,tostring(surf)))
                        end
                    end
                end
            end
        end
    end
    local function tickSystemGR(b,now)
        if not b.rows or #b.rows==0 or b.noHeight then return end
        local tbMode=isTankBattleMode(b)
        b.sysGRs=b.sysGRs or {}
        b.sysProbe=b.sysProbe or {}
        local ctx=b.gm
        if not obj(ctx) then return end
        -- Refresh water volumes + native HLL map bounds (TurnBackAreas & UMapMeta grid) and poll async gr_site_res.txt
        scanWaterVolumes(b)
        scanNativeMapBounds(b)
        pollGrSiteIpc(b,now)
        -- Self-healing underwater & out-of-bounds audit: if any previously spawned SystemGR is ever detected underwater,
        -- outside safe playable bounds / inside a TurnBackArea (e.g. spawned before native bounds arrived or on sector lock),
        -- or river-blocked after water sublevels streamed, cleanly remove & relocate it!
        local boundsRevBumped=(b.mapBoundsRev~=nil and b.boundsAuditRev~=b.mapBoundsRev)
        if now>=(b.waterAuditAt or 0) or (b.waterFileRev~=nil and b.waterAuditRev~=b.waterFileRev) or boundsRevBumped then
            local revBumped=(b.waterFileRev~=nil and b.waterAuditRev~=b.waterFileRev)
            b.waterAuditAt=now+5.0
            b.waterAuditRev=b.waterFileRev
            b.boundsAuditRev=b.mapBoundsRev
            for slotKey,sr in pairs(b.sysGRs) do
                if b.queries>=20 then break end
                if sr and not sr.dismantled and not sr.adopted and not sr.remagenPermRail and sr.at and liveObj(b,sr.actor) and id(sr.actor)==sr.key then
                    local relocWhy=nil
                    local isDefCir=(sr.tag=="def" or sr.tag=="atk_cap")
                    local okB,oobWhy=isSafePlayableGRPos(b,sr.team,sr.at.X,sr.at.Y,isDefCir and 1500 or 2000)
                    if not okB then
                        relocWhy="out_of_bounds("..tostring(oobWhy or "edge")..")"
                    elseif isPointOrHaloUnderwater(b,ctx,sr.at,450) then
                        relocWhy="underwater"
                    elseif revBumped and (sr.waterCnt or 0)==0 and b.waterVolumes and #b.waterVolumes>0
                        and (sr.tag=="atk1" or sr.tag=="atk2" or sr.tag=="atk3")
                        and not sr.crossRiver and not sr.midCorridor and (now-(sr.born or 0))<35.0 then
                        local tgtRow
                        for _,row in ipairs(b.rows or {}) do
                            if row.key==sr.flag then tgtRow=row; break end
                        end
                        local gDry=tgtRow and resolveTargetDryGoal(b,ctx,tgtRow) or sr.goal
                        if gDry and isSegmentWaterBlockedLua(b,ctx,sr.at,gDry) then
                            relocWhy="water_blocked_after_sublevel"
                        else
                            sr.waterRev=b.waterFileRev
                            sr.waterCnt=#b.waterVolumes
                        end
                    end
                    if relocWhy then
                        destroy(sr)
                        b.sysGRs[slotKey]=nil
                        if b.sysProbe then b.sysProbe[slotKey]=nil end
                        b.directorDue=0
                        botFixLog(("SystemGR [%s] %s detected -> relocating team=%d flag=%s at=%.0f,%.0f,%.0f"):format(
                            tostring(sr.tag),relocWhy,sr.team,tostring(sr.flag),sr.at.X,sr.at.Y,sr.at.Z))
                    end
                end
            end
        end
        local bases=getBases(b.state,b.map)
        local gmType=b.state and read(function() return b.state.GameModeType end,0) or 0
        local isOff=(gmType==3) or (b.director and b.director.isOffensive) or (b.map and b.map:lower():find("_off",1,true)~=nil)
        local offAtk=getOffensiveAttackingTeam(b)
        local atkByTeam={}
        local midInfoByTeam={}
        for team=1,2 do
            local td=b.director and b.director.teams[team]
            local ownHQ=hqCenter(bases,team)
            local isOffDef=isOff and (offAtk==1 or offAtk==2) and (team==3-offAtk)
            local atk=(not isOffDef) and ((td and td.atk) or (ownHQ and selectGoal(b,team,ownHQ))) or nil
            if atk and atk.team==team then atk=nil end
            atkByTeam[team]=atk
            if isOff and not atk then
                midInfoByTeam[team]=computeMidPoint(b,bases,team)
            end
        end
        -- Maintain existing permanent System GRs (NEVER auto-delete permanent GRs;
        -- cleanly retire temporary Red-Zone atk_flank GR when attacking sector advances,
        -- and retire def_mid GR if the middle row is captured by attackers!)
        ensureRemagenPermanentRailGRs(b,ctx,bases,now)
        for slotKey,r in pairs(b.sysGRs) do
            if r.remagenPermRail then
                -- Permanent Remagen Railway Bridgehead GR: managed & auto-restored by ensureRemagenPermanentRailGRs!
            elseif r.flank or r.tag=="atk_flank" or r.tag=="atk_flank_l" or r.tag=="atk_flank_r" then
                local curAtk=atkByTeam[r.team]
                if not curAtk or curAtk.key~=r.flag then
                    destroy(r)
                    b.sysGRs[slotKey]=nil
                    b.directorDue=0
                    botFixLog(("SystemGR [%s] retired team=%d oldFlag=%s newFlag=%s"):format(
                        tostring(r.tag),r.team,tostring(r.flag),tostring(curAtk and curAtk.key or "none")))
                elseif not liveObj(b,r.actor) or id(r.actor)~=r.key then
                    b.sysGRs[slotKey]=nil
                    b.directorDue=0
                    botFixLog(("SystemGR [%s] team=%d flag=%s dismantled/destroyed"):format(
                        tostring(r.tag),r.team,tostring(r.flag)))
                else
                    read(function()
                        if r.actor.DamageFilterType~=4 then r.actor.DamageFilterType=4 end
                        if r.actor.WaveIntervalSeconds~=2.0 then r.actor.WaveIntervalSeconds=2.0 end
                    end)
                end
            elseif r.tag=="def_mid" then
                local mi=midInfoByTeam[r.team]
                if not isOff or atkByTeam[r.team]~=nil or not mi or not mi.owned then
                    destroy(r)
                    b.sysGRs[slotKey]=nil
                    if b.sysProbe then b.sysProbe[slotKey]=nil end
                    botFixLog(("SystemGR [def_mid] retired team=%d midOrder=%s"):format(
                        r.team,tostring(r.midOrder or (mi and mi.order) or "?")))
                elseif not r.dismantled then
                    if liveObj(b,r.actor) and id(r.actor)==r.key then
                        read(function()
                            if r.actor.DamageFilterType~=4 then r.actor.DamageFilterType=4 end
                            if r.actor.WaveIntervalSeconds~=2.0 then r.actor.WaveIntervalSeconds=2.0 end
                        end)
                    else
                        r.dismantled=true;r.actor=nil
                        botFixLog(("SystemGR [%s] manually dismantled"):format(slotKey))
                    end
                end
            elseif not r.dismantled then
                -- In Tank Battle Mode, cleanly retire stale frontline Attack GRs when the attacking target advances
                -- so the tactical map stays clean and only shows current frontline player spawns.
                if tbMode and (r.tag=="atk1" or r.tag=="atk2" or r.tag=="atk3") then
                    local curAtk=atkByTeam[r.team]
                    if not curAtk or curAtk.key~=r.flag then
                        destroy(r)
                        b.sysGRs[slotKey]=nil
                        if b.sysProbe then b.sysProbe[slotKey]=nil end
                        b.directorDue=0
                        botFixLog(("[TANK-BATTLE-GR] Retired stale [%s] team=%d oldFlag=%s newFlag=%s"):format(
                            tostring(r.tag),r.team,tostring(r.flag),tostring(curAtk and curAtk.key or "none")))
                    elseif liveObj(b,r.actor) and id(r.actor)==r.key then
                        read(function()
                            if not r.adopted and r.actor.DamageFilterType~=4 then r.actor.DamageFilterType=4 end
                            if r.actor.WaveIntervalSeconds~=2.0 then r.actor.WaveIntervalSeconds=2.0 end
                        end)
                    else
                        r.dismantled=true;r.actor=nil
                        botFixLog(("SystemGR [%s] manually dismantled"):format(slotKey))
                    end
                elseif liveObj(b,r.actor) and id(r.actor)==r.key then
                    read(function()
                        if not r.adopted and r.actor.DamageFilterType~=4 then r.actor.DamageFilterType=4 end
                        if r.actor.WaveIntervalSeconds~=2.0 then r.actor.WaveIntervalSeconds=2.0 end
                    end)
                else
                    r.dismantled=true;r.actor=nil
                    botFixLog(("SystemGR [%s] manually dismantled"):format(slotKey))
                end
            end
        end
        local humanTeam=(b.humanSide==1 or b.humanSide==2) and b.humanSide or b.side
        if tbMode then
            -- Tank Battle Mode Forward Player Spawns:
            -- Maintain clean frontline Attack (atk1) + Strongpoint Defense (def) + Rear Defense (def_rear) GRs
            -- so human players can deploy directly near the tank frontline instead of driving from HQ!
            -- (0 AI infantry spawn here; DamageFilterType=4 keeps them safe from stray tank shells/bombs.)
            for team=1,2 do
                local td=b.director and b.director.teams[team]
                local ownHQ=hqCenter(bases,team)
                local atk=atkByTeam[team]
                if atk then
                    local remMidHasPerm=isRemagenMapAny(b) and ((atk.order or -1)==2) and
                        b.sysGRs[(team==1) and "1:rem_rail:bridge_n" or "2:rem_rail:bridge_s"]~=nil
                    if not remMidHasPerm then
                        ensureSysGR(b,ctx,bases,team,atk,"atk1",1,now)
                    end
                end
                local curDef=(td and td.def) or selectDefendGoal(b,team,ownHQ)
                if curDef and curDef.team==team then
                    ensureSysGR(b,ctx,bases,team,curDef,"def",0,now)
                    ensureSysGR(b,ctx,bases,team,curDef,"def_rear",2,now)
                end
                for _,s in ipairs(b.rows) do
                    if s.team==team and (not curDef or s.key~=curDef.key) then
                        ensureSysGR(b,ctx,bases,team,s,isOff and atk and "atk_cap" or "def",0,now)
                    end
                end
                if isOff and not atk and humanTeam==team then
                    ensureDefMidGR(b,ctx,bases,team,midInfoByTeam[team],now)
                end
            end
            return
        end
        for team=1,2 do
            local td=b.director and b.director.teams[team]
            local ownHQ=hqCenter(bases,team)
            local atk=atkByTeam[team]
            local teamSize=(b.teamSlots and b.teamSlots[team]) or 0
            local largeArmy=(teamSize>=42)
            -- 1. Wide-Frontline Attack GRs (scales with army size: atk1 + atk2, plus atk3 for large armies >=42 bots!)
            --    Delayed during post-capture consolidation window (atkGrUnlockAt) so attackers consolidate first!
            if atk and now>=(td and td.atkGrUnlockAt or 0) then
                local remMidHasPerm=isRemagenMapAny(b) and ((atk.order or -1)==2) and
                    b.sysGRs[(team==1) and "1:rem_rail:bridge_n" or "2:rem_rail:bridge_s"]~=nil
                if not remMidHasPerm then
                    ensureSysGR(b,ctx,bases,team,atk,"atk1",1,now)
                end
                ensureSysGR(b,ctx,bases,team,atk,"atk2",-1,now)
                if largeArmy and not remMidHasPerm then
                    ensureSysGR(b,ctx,bases,team,atk,"atk3",3,now)
                end
            end
            -- 2. Defense / Captured Strongpoint GRs (BOTH Offensive AND Warfare now deploy rear defense GRs;
            --    large armies >=42 bots/side deploy dual angled rear-flank def_rear_l & def_rear_r!)
            if isOff then
                if not atk then
                    local curDef=(td and td.def) or selectDefendGoal(b,team,ownHQ)
                    if curDef then
                        ensureSysGR(b,ctx,bases,team,curDef,"def",0,now)
                        if largeArmy then
                            ensureSysGR(b,ctx,bases,team,curDef,"def_rear_l",-21,now)
                            ensureSysGR(b,ctx,bases,team,curDef,"def_rear_r",21,now)
                        else
                            ensureSysGR(b,ctx,bases,team,curDef,"def_rear",2,now)
                        end
                    end
                    -- Pre-build next-row fallback rear GR on Offensive so the moment A falls, B ALREADY has >=2 open GRs!
                    local nextFallbackSec,nextFallbackDist=nil,1e18
                    for _,s in ipairs(b.rows) do
                        if s.team==team and (not curDef or s.key~=curDef.key) then
                            ensureSysGR(b,ctx,bases,team,s,"def",0,now)
                            if curDef and curDef.at and s.at then
                                local dCur=dist(curDef.at,s.at)
                                if dCur<nextFallbackDist then nextFallbackDist=dCur;nextFallbackSec=s end
                            end
                        end
                    end
                    if nextFallbackSec then
                        ensureSysGR(b,ctx,bases,team,nextFallbackSec,"def_rear",2,now)
                    end
                    if humanTeam==team then
                        ensureDefMidGR(b,ctx,bases,team,midInfoByTeam[team],now)
                    end
                else
                    for _,s in ipairs(b.rows) do
                        if s.team==team then
                            ensureSysGR(b,ctx,bases,team,s,"atk_cap",0,now)
                        end
                    end
                end
            else
                local curDef=(td and td.def) or selectDefendGoal(b,team,ownHQ)
                for _,s in ipairs(b.rows) do
                    if s.team==team then
                        ensureSysGR(b,ctx,bases,team,s,"def",0,now)
                    end
                end
                if curDef and curDef.team==team then
                    if largeArmy then
                        ensureSysGR(b,ctx,bases,team,curDef,"def_rear_l",-21,now)
                        ensureSysGR(b,ctx,bases,team,curDef,"def_rear_r",21,now)
                    else
                        ensureSysGR(b,ctx,bases,team,curDef,"def_rear",2,now)
                    end
                end
            end
        end
        -- 3. Auto Red-Zone / Infiltration Flank GRs (driven by C++ Director flank_gr_req.txt)
        pcall(tickFlankGR,b,ctx,isOff,atkByTeam,now)
        -- 4. Strongpoint Defender GR Auto-Rebuild after loss & retake (driven by C++ Director def_gr_respawn_req.txt)
        pcall(tickDefGrRespawn,b,ctx,bases,now)
    end
    -- Proximity GR Dismantle (every 0.5s):
    -- Scan ALL Garrisons (System GR + Player GR + AI GR + Native GR). If living enemy AI Bot(s) stay
    -- within 10m (1000cm) continuously for >= 2.0s, remove that Garrison cleanly.
    -- Applies to player's own GRs as well; human players approaching enemy GRs still dismantle manually.
    local function tickProximityGRDismantle(b,now)
        if isTankBattleMode(b) then return end
        if now<(b.proxGrAt or 0) then return end
        b.proxGrAt=now+0.5
        if not liveObj(b,b.state) or not b.slots then return end
        b.grProx=b.grProx or {}
        b.grProxLog=b.grProxLog or {}
        -- Reuse maintained q.alive/q.pos/q.lifeHUD (no per-tick GetHealthState/GetCurrentHealth reflection storm!)
        local aliveBots={}
        for _,q in ipairs(b.slots) do
            if q.alive and q.pos and q.lifeHUD and liveObj(b,q.pawn) then
                aliveBots[#aliveBots+1]={bot=q,team=q.team,pos=q.pos}
            end
        end
        local garrisons={}
        local seenGR={}
        local permRailSet={}
        for _,sr in pairs(b.sysGRs or {}) do
            if sr and sr.remagenPermRail then
                if sr.key then permRailSet[sr.key]=true end
                if liveObj(b,sr.actor) then permRailSet[id(sr.actor)]=true end
            end
        end
        local function considerGR(a)
            if not liveObj(b,a) then return end
            if not kind(a,"/Script/HLL.Garrison") then return end
            if not liveObj(b,a) then return end
            local k=id(a)
            if not k or seenGR[k] or permRailSet[k] then return end
            local grTeam=read(function() return a.m_OwningTeam end,0)
            if grTeam~=1 and grTeam~=2 then return end
            local at=liveObj(b,a) and loc(a) or nil
            if not at then return end
            seenGR[k]=true
            garrisons[#garrisons+1]={key=k,actor=a,team=grTeam,at=at}
        end
        local sp=read(function() return b.state.RegisteredSpawns end)
        if sp then
            local nSp=read(function() return nitems(sp,512) end,0)
            for i=1,nSp do
                local a=read(function() return sp[i] end)
                if a then considerGR(a) end
            end
        end
        for _,sr in pairs(b.sysGRs or {}) do
            if sr and not sr.dismantled and not sr.remagenPermRail then
                if liveObj(b,sr.actor) and id(sr.actor)==sr.key then
                    considerGR(sr.actor)
                else
                    sr.dismantled=true;sr.actor=nil
                end
            end
        end
        for pk,pr in pairs(b.posts or {}) do
            if pr and not pr.op then
                if liveObj(b,pr.actor) and id(pr.actor)==pr.key then
                    considerGR(pr.actor)
                else
                    b.posts[pk]=nil
                end
            end
        end
        if #garrisons>0 and #aliveBots>0 and not b.proxGrReady then
            b.proxGrReady=true
            botFixLog(("GR proximity monitor active: garrisons=%d aliveBots=%d"):format(#garrisons,#aliveBots))
        end
        -- Prune timers for removed Garrisons
        for k in pairs(b.grProx) do
            if not seenGR[k] then b.grProx[k]=nil;b.grProxLog[k]=nil end
        end
        for _,gr in ipairs(garrisons) do
            local bestIn10,bestIn10D
            local nearBot,nearD
            for _,e in ipairs(aliveBots) do
                if e.team==3-gr.team then
                    local d=dist(e.pos,gr.at)
                    local dz=math.abs(e.pos.Z-gr.at.Z)
                    if dz<450 then
                        if d<=1500 and (not nearD or d<nearD) then
                            nearBot=e;nearD=d
                        end
                        if d<=1000 and (not bestIn10D or d<bestIn10D) then
                            bestIn10=e;bestIn10D=d
                        end
                    end
                end
            end
            local prev=b.grProx[gr.key]
            local held=0
            local removed=false
            if bestIn10 then
                local since=(prev and prev.since) or now
                held=now-since
                if held>=1.95 then
                    removed=true
                    -- 1. System GR: mark dismantled BEFORE destroying so tickSystemGR will not respawn it
                    local sysSlot
                    for sk,sr in pairs(b.sysGRs or {}) do
                        if sr and (sr.key==gr.key or (liveObj(b,sr.actor) and id(sr.actor)==gr.key)) then
                            if sr.flank or sr.tag=="atk_flank" then
                                b.sysGRs[sk]=nil
                                b.directorDue=0
                            else
                                sr.dismantled=true
                                sr.actor=nil
                            end
                            sysSlot=sk
                            break
                        end
                    end
                    -- 2. AI/manual post GR: clear tracking table entry
                    local postKey
                    for pk,pr in pairs(b.posts or {}) do
                        if pr and not pr.op and (pr.key==gr.key or (liveObj(b,pr.actor) and id(pr.actor)==gr.key)) then
                            b.posts[pk]=nil
                            postKey=pk
                            break
                        end
                    end
                    if b.personal and not b.personal.op and (b.personal.key==gr.key or (liveObj(b,b.personal.actor) and id(b.personal.actor)==gr.key)) then
                        b.personal=nil
                    end
                    -- 3. Remove actor cleanly via authoritative K2_DestroyActor (unregisters from RegisteredSpawns & map)
                    read(function()
                        if liveObj(b,gr.actor) and id(gr.actor)==gr.key then
                            gr.actor:K2_DestroyActor()
                        end
                    end)
                    b.grProx[gr.key]=nil
                    b.grProxLog[gr.key]=nil
                    local teamName=(gr.team==1) and "Axis" or "Allies"
                    local kindTag=sysSlot and ("sys:"..sysSlot) or (postKey and ("post:"..postKey) or "native")
                    botFixLog(("GR proximity removed team=%s by bot %s (botTeam=%d dist=%.1fm held=%.1fs kind=%s at=%.0f,%.0f,%.0f)"):format(
                        teamName,tostring(bestIn10.bot.tag),bestIn10.team,bestIn10D/100,held,kindTag,gr.at.X,gr.at.Y,gr.at.Z))
                else
                    b.grProx[gr.key]={since=since,bot=bestIn10.bot,d=bestIn10D}
                end
            else
                b.grProx[gr.key]=nil
            end
            if nearBot and not removed then
                if now>=(b.grProxLog[gr.key] or 0) then
                    b.grProxLog[gr.key]=now+5.0
                    local teamName=(gr.team==1) and "Axis" or "Allies"
                    local kindTag="native"
                    for sk,sr in pairs(b.sysGRs or {}) do
                        if sr and sr.key==gr.key then kindTag="sys:"..sk;break end
                    end
                    botFixLog(("GR proximity contact team=%s minDist=%.1fm held=%.1fs bot=%s kind=%s"):format(
                        teamName,nearD/100,held,tostring(nearBot.bot.tag),kindTag))
                end
            end
        end
    end
    local function stop(b)
        restoreCosts(b)
        for k,r in pairs(b.posts or {}) do destroy(r);b.posts[k]=nil end
        for k,r in pairs(b.sysGRs or {}) do if not r.adopted then destroy(r) end;b.sysGRs[k]=nil end
        b.sysProbe=nil;b.sysNoAnchor=nil;b.grProx=nil;b.grProxLog=nil;b.proxGrAt=nil;b.proxGrReady=nil
        b.flankGrJob=nil;b.flankGrSeenSig=nil;b.flankReqPollAt=nil
        b.grSiteIpc=nil;b.targetDryGoal=nil;b.waterAuditAt=nil;b.waterAuditRev=nil
    end
    local function opClustered(b,team,selfKey,at,checkGr)
        if not at then return false end
        for rk,row in pairs(b.posts or {}) do
            if rk~=selfKey and row and row.team==team and row.at then
                if row.op and dist(at,row.at)<5000 then return true end
                if checkGr and not row.op and dist(at,row.at)<3000 then return true end
            end
        end
        local sp=liveObj(b,b.state) and read(function() return b.state.RegisteredSpawns end) or nil
        if sp then
            local selfActor=selfKey and b.posts and b.posts[selfKey] and b.posts[selfKey].actor
            local nSp=read(function() return nitems(sp,512) end,0)
            for i=1,nSp do
                local a=read(function() return sp[i] end)
                if liveObj(b,a) and (not selfActor or not same(a,selfActor)) and read(function() return a.m_OwningTeam end,0)==team then
                    local aAt=loc(a)
                    if aAt then
                        if kind(a,"/Script/HLL.Outpost") and dist(at,aAt)<5000 then return true end
                        if checkGr and kind(a,"/Script/HLL.Garrison") and dist(at,aAt)<3000 then return true end
                    end
                end
            end
        end
        if checkGr then
            for _,sr in pairs(b.sysGRs or {}) do
                if sr and not sr.dismantled and sr.team==team and sr.at and dist(at,sr.at)<3000 then
                    return true
                end
            end
        end
        return false
    end
    -- A single officer checks a single reachable site in each time slice.
    -- Bias fan angles forward/flank-forward relative to target bearing so OPs step forward toward the objective.
    local fan={0.35,-0.35,0.85,-0.85,1.35,-1.35,1.85,-1.85}
    local function attempt(b,s,now,op,k)
        local i=((s.probeNo or 0)%#fan)+1
        s.probeNo=i;s.postTry=now+.44
        s.opAttempts=(s.opAttempts or 0)+1
        local relaxed=op and not s.manual and (s.opAttempts>#fan)
        local angle=bearing(s.pos,s.targetAt)+fan[i]
        local r=389+math.floor((i-1)/2)*87
        local c=step(s.pos,math.cos(angle)*r,math.sin(angle)*r)
        b.siteChecks=(b.siteChecks or 0)+1
        local p,why=site(b,s,c,s.targetAt,op,relaxed)
        if p then
            build(b,s,p,op,k,now)
            if b.posts[k] and b.posts[k].born==now then
                b.completed=(b.completed or 0)+1; s.probeNo=nil; s.opAttempts=0
                return
            end
            why="spawn"
        end
        b.rejected=why or "blocked"
    end
    local function tick(b,now)
        if b.foreign or b.locked then return end
        pcall(zeroConstructCosts,b,now)
        if obj(b.state) and obj(b.state:GetWorld()) then
            local ok,err=pcall(tickProximityGRDismantle,b,now)
            if not ok then
                once(b,"proxGrErr","GR proximity error: "..tostring(err):sub(-180))
                botFixLog("GR proximity error: "..tostring(err):sub(-180))
            end
        end
        if now<(b.postAt or 0) or b.queries>14 then return end
        if not obj(b.state:GetWorld()) then return end
        b.postAt=now+.19
        local okSysGr,errSysGr=pcall(tickSystemGR,b,now)
        if not okSysGr then
            once(b,"sysGrErr","SystemGR tick error: "..tostring(errSysGr):sub(-180))
            botFixLog("SystemGR tick error: "..tostring(errSysGr):sub(-180))
        end
        if b.noHeight then once(b,"postsHeight","construction waiting for terrain traces");return end
        b.posts=b.posts or {};b.cooldowns=b.cooldowns or {}
        for k,r in pairs(b.posts) do
            -- Never auto-delete Garrisons! Only clean up entries whose actors were dismantled in-world,
            -- or old Squad Outposts whose squad's true active goal has shifted.
            if not liveObj(b,r.actor) or (r.key and id(r.actor)~=r.key) then
                b.posts[k]=nil
            elseif not r.manual and r.op then
                local sec=b.sections and b.sections[r.team] and b.sections[r.team][r.unit]
                local current=sec and sec.order and sec.order.goal
                if not current then
                    if r.role=="defend" then current=selectDefendGoal(b,r.team,r.at)
                    else current=selectGoal(b,r.team,r.at) end
                end
                if not current or current.key~=r.flag or (r.goal and dist(current.at,r.goal)>1500) then
                    destroy(r);b.posts[k]=nil;b.cooldowns[k]=0
                end
            end
        end
        if now>=(b.buildReport or 0) then
            b.buildReport=now+15
            note(("construction probes=%d built=%d lastReject=%s"):format(b.siteChecks or 0,b.completed or 0,b.rejected or "-"))
        end
        local officersTried=0
        for i=1,#b.slots do
            local n=(b.builder or 0)%#b.slots+1
            b.builder=n
            local s=b.slots[n]
            local hit=s.lifeHUD and s.lifeHUD.hurt
            if s.leader and s.member and s.pos and s.alive and (not hit or now-hit.at>5) and now>=(s.postTry or 0) then
                local goal,sec=squadGoal(b,s,s.pos)
                if goal and goal.at then
                    if s.flag~=goal.key then s.opAttempts=0;s.probeNo=nil end
                    local isAtkSq=sec and sec.order and sec.order.role=="attack"
                    -- Consolidation OP Gate: during post-capture consolidation, attackers may NOT drop forward OPs targeting next sector B!
                    local tdOp=b.director and b.director.teams and b.director.teams[s.team]
                    local opBlockedByConsolidate=isAtkSq and tdOp and now<(tdOp.atkGrUnlockAt or 0) and (goal.key~=tdOp.capturedKey)
                    s.flag=goal.key;s.targetAt=goal.at;s.role=isAtkSq and "attack" or "defend"
                    local d=dist(s.pos,goal.at)
                    local minD=isAtkSq and 3000 or 3200
                    local maxD=isAtkSq and 26000 or 16500
                    if not opBlockedByConsolidate and d>=minD and d<=maxD then
                        local o=tostring(s.team)..":"..s.unit
                        local oldOp=b.posts[o]
                        local wantRefresh=false
                        if not oldOp or oldOp.flag~=goal.key or not oldOp.at then
                            wantRefresh=true
                        elseif isAtkSq then
                            local oldDist=dist(oldOp.at,goal.at)
                            local pushedForward=(oldDist-d)>=3000
                            local movedLateral=(dist(s.pos,oldOp.at)>=7500) and (d<=oldDist+3500)
                            local clustered=opClustered(b,s.team,o,oldOp.at,false) and (d<=math.max(18000,oldDist+4000))
                            wantRefresh=pushedForward or movedLateral or clustered
                        else
                            local oldDist=dist(oldOp.at,goal.at)
                            local spreadOut=dist(s.pos,oldOp.at)>=6500
                            local clustered=opClustered(b,s.team,o,oldOp.at,true)
                            local pullForward=(oldDist>13500) and (d<oldDist-2500)
                            wantRefresh=spreadOut or clustered or pullForward
                        end
                        if wantRefresh and now>(b.cooldowns[o] or 0) and living(s) then
                            local ok,err=pcall(attempt,b,s,now,true,o)
                            if not ok then
                                s.postTry=now+2
                                once(b,"postFail","construction retry: "..tostring(err):sub(-165))
                            end
                            officersTried=officersTried+1
                            if officersTried>=3 or b.queries>=26 then return end
                        end
                    end
                end
            end
        end
    end
    return {tick=tick,spawn=spawn,stop=stop,build=build}
end)()

local function joinSquad(b,bot)
    local ps,st,gm=bot.ps,b.state,b.gm
    if not controlled(bot) or not same(ps,bot.ai.PlayerState) or not ps.bIsABot then return end
    local group=b.unitsByTeam[bot.team]
    local units=bot.team==1 and st.AxisPlatoons or st.AlliesPlatoons
    -- Cap bot infantry squads at 10 per team (well below HLL's 18-squad limit) so the human player
    -- ALWAYS has plenty of open infantry unit slots on BOTH sides even with 60 enemy bots!
    local maxBotPlatoons=10
    local unitKey=((bot.unit-1)%maxBotPlatoons)+1
    local slot=group[unitKey]
    if not slot or not obj(slot.actor) then
        local j=nitems(units,128)+1
        for i=1,j-1 do if not obj(units[i]) then j=i;break end end
        if j>maxBotPlatoons then
            local pool={}
            for k,s in pairs(group) do
                if s and obj(s.actor) and s.actor.Team==bot.team then pool[#pool+1]={k=k,s=s} end
            end
            table.sort(pool,function(a,c) return a.k<c.k end)
            if #pool>0 then
                slot=pool[((bot.unit-1)%#pool)+1].s
                group[unitKey]=slot
            else
                for i=1,math.min(24,nitems(units,128)) do
                    local u=units[i]
                    if obj(u) and u.Team==bot.team then
                        slot={actor=u,key=id(u),ordinal=i-1}
                        group[unitKey]=slot
                        break
                    end
                end
            end
            if not slot then error("no spare infantry index") end
        else
            local pose=trans(bot.pos,0)
            local cls=obj(b.clsPlatoon) and b.clsPlatoon or findClass("/Script/HLL.HLLPlatoon")
            if obj(cls) then b.clsPlatoon=cls end
            local platoon=assert(create(b.game,gm,cls,pose,nil),"platoon creation refused")
            assert(kind(platoon,"/Script/HLL.HLLPlatoon"),"bad platoon")
            platoon.Team=bot.team;platoon.Type=enum("EPlatoonType","Infantry",0)
            finish(b.game,platoon,pose)
            local row=index(units,platoon)
            if not row then
                if j<=nitems(units) and obj(units[j]) then j=nitems(units)+1 end
                units[j]=platoon
                row=index(units,platoon)
            end
            assert(row,"platoon missing from team")
            slot={actor=platoon,key=id(platoon),ordinal=row-1,ownerUnit=bot.unit}
            group[unitKey]=slot
            note(bot.tag.." infantry unit="..short(platoon).." index="..slot.ordinal.." team="..tostring(platoon.Team))
        end
    end
    local unit=slot.actor
    assert(unit.Team==bot.team and id(unit)==slot.key,"foreign platoon")
    local existing=ps:GetPlatoon()
    if obj(existing) and not same(existing,unit) then error("NPC assigned a different platoon") end
    local wanted=bot.roleId or b.role
    local info=ps.RepPlayerInfo
    local wantLead=bot.leader and (slot.ownerUnit==bot.unit or not obj(unit.Officer))
    local lead=wantLead and not same(unit.Officer,ps)
    if bot.member and same(existing,unit) and (index(unit.Members,ps) or nitems(unit.Members)>=6)
        and info.PlayerRole==wanted and info.PlatoonIndex==slot.ordinal and not lead then return end
    if not same(existing,unit) then ps:SetPlatoon(unit) end
    local inMembers=index(unit.Members,ps)~=nil
    if not inMembers and nitems(unit.Members)<6 then
        register(unit.Members,ps)
        inMembers=index(unit.Members,ps)~=nil
    end
    if lead then unit.Officer=ps end
    ps.RepPlayerInfo.PlatoonIndex=slot.ordinal
    ps.RepPlayerInfo.PlayerRole=wanted
    if read(function() return ps:GetPlayerRole() end,wanted)~=wanted then
        ps:SetPlayerRole(wanted)
    end
    if lead then pcall(function() if unit.OnRep_Officer then unit:OnRep_Officer() end end) end
    unit:OnRep_Members()
    bot.member=same(ps:GetPlatoon(),unit) and (inMembers or nitems(unit.Members)>=6)
        and ps.RepPlayerInfo.PlatoonIndex==slot.ordinal and ps.RepPlayerInfo.PlayerRole==wanted
        and read(function() return ps:GetPlayerRole() end,wanted)==wanted
        and (not wantLead or same(unit.Officer,ps))
    note(("%s roster name=%s squad=%s verified=%s members=%d index=%d role=%s:%d appearance=%s"):format(bot.tag,
        str(ps:GetPlayerName()),short(ps:GetPlatoon()),tostring(bot.member),nitems(unit.Members),
        slot.ordinal,bot.roleName,wanted,bot.appearance or "-"))
end
local function rosterStep(b,bot,now)
    if now>=bot.unitDue then
        bot.unitDue=now+4
        local ok,err=pcall(joinSquad,b,bot)
        if ok and bot.member then bot.unitDue=now+20+bot.num%7*.11 end
        if not ok then once(b,"squadError","unit registration: "..tostring(err):sub(1,270)) end
        -- Native human-match counters drive warmup/camera phases. Bot UI membership
        -- is based on PlayerArray and platoons; don't overwrite those phase inputs.
    end
end

-- With HLLBotFix active, dead ShooterBots play native ragdoll and despawn cleanly after 5s,
-- and non-death retired bots can be destroyed directly without detaching the local player.
local function retireBody(b,bot,p)
    if not kind(p,"/Script/HLL.ShooterBot") or id(p)~=bot.body then return end
    if same(p,b.hero) or same(p,b.pc.AcknowledgedPawn) or same(p,b.pc:K2_GetPawn()) then return end
    if controlled(bot) and same(bot.ai:K2_GetPawn(),p) then bot.ai:UnPossess() end
    if not usableActor(b,p) then return end
    local status=read(function() return p:GetHealthState() end,-1)
    local hp=read(function() return p:GetCurrentHealth() end,-1)
    if status==1 then
        read(function() p:LetGo(true) end)
    elseif status==2 and hp>0 then
        read(function() p:K2_DestroyActor() end)
    end
end
local retireSlotFull
local function fallen(b,bot,st,now)
    local lived=bot.alive
    local p=bot.pawn
    local oldBody=bot.body
    if controlled(bot) and obj(b.gm) then markDeployed(b.gm,bot,false) end
    if obj(bot.ps) and bot.ps.bIsABot and b.roster[id(bot.ps)]==bot then
        bot.ps.PlayingState=0
    end
    retireBody(b,bot,p)
    if oldBody then bot.deadBody=oldBody end
    bot.nextLife=now+cfg.respawn
    bot.pos=nil;bot.alive=false;bot.phase="wait";bot.pawn=nil;bot.body=nil;bot.weapon=nil;bot.spawnedGun=nil
    bot.lifeHUD=nil;bot.hurtPending=nil;bot.farMarkerHidden=nil
    bot.strideProbe=nil
    if lived then note(bot.tag.." down life="..bot.life.." respawn in "..cfg.respawn.."s") end
    if bot.pendingRetire and retireSlotFull then
        bot.pendingRetire=nil
        retireSlotFull(b,bot,now,true)
    end
end
-- Safe TArray element removal helper (handles UE4SS versions with/without TArray:Remove).
local function removeFromArray(arr,targetObj)
    if not arr or not targetObj then return false end
    local targetKey=id(targetObj)
    if not targetKey then return false end
    local okN,n=pcall(nitems,arr,16384)
    if not okN or not n or n<=0 then return false end
    local found=false
    local keep={}
    for i=1,n do
        local elem=read(function() return arr[i] end)
        local ek=elem and id(elem) or nil
        if ek==targetKey then
            found=true
        elseif obj(elem) then
            keep[#keep+1]=elem
        end
    end
    if not found then return false end
    local emptied=pcall(function() arr:Empty() end)
    if emptied then
        local okFill=pcall(function()
            for i=1,#keep do arr[i]=keep[i] end
        end)
        if okFill and read(function() return arr:GetArrayNum() end,-1)==#keep then
            return true
        end
    end
    local shifted=pcall(function()
        for i=1,#keep do arr[i]=keep[i] end
        for i=#keep+1,n do arr[i]=nil end
    end)
    if shifted and read(function() return arr:GetArrayNum() end,-1)==#keep then
        return true
    end
    return false
end
local function pushAIPool(b,team,ai)
    if not obj(ai) or not kind(ai,"/Script/HLL.ShooterAIController") or kind(ai,"/Script/Engine.PlayerController") then
        return false
    end
    if b and obj(b.gm) then
        local listed=read(function() return b.gm.m_deployedPlayerControllers end)
        if listed then pcall(function() if listed:Contains(ai) then listed:Remove(ai) end end) end
        pcall(removeFromArray,b.gm.BotControllers,ai)
    end
    pcall(function() if obj(ai:K2_GetPawn()) then ai:UnPossess() end end)
    pcall(function() ai.PlayerState=nil end)
    if b and (team==1 or team==2) and not b.locked and liveObj(b,ai) then
        b.aiPool=b.aiPool or {{},{}}
        local pool=b.aiPool[team]
        if #pool<MAX_AI_POOL_PER_TEAM then
            local ak=id(ai)
            local dup=false
            for i=1,#pool do
                if id(pool[i])==ak then dup=true; break end
            end
            if not dup then
                pcall(function() ai:SetActorTickEnabled(false) end)
                pool[#pool+1]=ai
                return true
            end
            return true
        end
    end
    destroyAIController(ai)
    return false
end
local function _getHealthState(p) return p:GetHealthState() end
-- Compact dead/invalid (including GetHealthState()==0 corpses, and optionally a specific target)
-- entries from st.Bots safely while preserving/rebuilding s.botRow for every surviving slot!
local function compactDeadBots(b,st,targetObj)
    if not obj(st) then return false end
    local arr=read(function() return st.Bots end)
    if not arr then return false end
    local okN,n=pcall(nitems,arr,16384)
    if not okN or not n or n<=0 then return false end
    local targetKey=targetObj and id(targetObj) or nil
    local keep,keepIdx={},{}
    local changed=false
    for i=1,n do
        local elem=read(function() return arr[i] end)
        if not obj(elem) then
            changed=true
        else
            local ek=id(elem)
            local isDeadCorpse=false
            if kind(elem,"/Script/HLL.ShooterBot") then
                local okH,hs=pcall(_getHealthState,elem)
                if okH and hs==0 then isDeadCorpse=true end
            end
            if not ek or (targetKey and ek==targetKey) or isDeadCorpse then
                changed=true
            else
                keep[#keep+1]=elem
                keepIdx[ek]=#keep
            end
        end
    end
    if not changed then return false end
    local okRebuild=false
    if pcall(function() arr:Empty() end) then
        local okFill=pcall(function()
            for i=1,#keep do arr[i]=keep[i] end
        end)
        okRebuild=okFill and read(function() return arr:GetArrayNum() end,-1)==#keep
    end
    if not okRebuild then
        local shifted=pcall(function()
            for i=1,#keep do arr[i]=keep[i] end
            for i=#keep+1,n do arr[i]=nil end
        end)
        okRebuild=shifted and read(function() return arr:GetArrayNum() end,-1)==#keep
    end
    if okRebuild and b and b.slots then
        for _,s in ipairs(b.slots) do
            local pk=(s.alive and obj(s.pawn)) and id(s.pawn) or nil
            s.botRow=pk and keepIdx[pk] or nil
        end
    end
    return okRebuild
end
-- Full hard retirement for an infantry bot slot: destroys pawn (live or downed),
-- removes from HLLPlatoon, destroys PlayerState (native Tab scoreboard), removes & destroys AIController,
-- clears roster/scores, and resets slot fields so future re-enable cleanly recreates everything in birth().
retireSlotFull=function(b,u,now,skipCompact)
    if not b or not u then return end
    local gm=b.gm
    local st=b.state
    local ai=u.ai
    local p=u.pawn
    local ps=u.ps
    -- 1. Unpossess & force-destroy live OR downed pawn (NEVER human pawn!), clear deployed set
    if controlled(u) and obj(gm) then
        pcall(markDeployed,gm,u,false)
    elseif obj(gm) and obj(ai) and kind(ai,"/Script/HLL.ShooterAIController") and not kind(ai,"/Script/Engine.PlayerController") then
        local listed=read(function() return gm.m_deployedPlayerControllers end)
        if listed then pcall(function() if listed:Contains(ai) then listed:Remove(ai) end end) end
    end
    if obj(ai) and kind(ai,"/Script/HLL.ShooterAIController") and not kind(ai,"/Script/Engine.PlayerController") then
        pcall(function() if obj(ai:K2_GetPawn()) then ai:UnPossess() end end)
    end
    if obj(p) and kind(p,"/Script/HLL.ShooterBot") then
        local isHumanPawn=(obj(b.hero) and same(p,b.hero))
            or (obj(b.pc) and same(p,b.pc.AcknowledgedPawn))
            or (obj(b.pc) and same(p,b.pc:K2_GetPawn()))
        if not isHumanPawn then
            pcall(function() p:SetActorHiddenInGame(true); p:SetActorEnableCollision(false) end)
            pcall(function() p:K2_DestroyActor() end)
        end
    end
    -- 2. Remove u.ps from HLLPlatoon.Members (and clear Officer if equal)
    if not obj(ps) and obj(ai) then
        ps=read(function() return ai.PlayerState end)
    end
    local psKey=ps and id(ps) or nil
    if obj(ps) and psKey~=b.human and read(function() return ps.bIsABot==true end,false) then
        local pl=read(function() return ps:GetPlatoon() end)
        if obj(pl) then
            pcall(removeFromArray,pl.Members,ps)
            if read(function() return same(pl.Officer,ps) end,false) then
                pcall(function()
                    pl.Officer=nil
                    if pl.OnRep_Officer then pl:OnRep_Officer() end
                end)
            end
            pcall(function() if pl.OnRep_Members then pl:OnRep_Members() end end)
        end
        -- 3. Delete b.roster[psKey] & b.scores[psKey], destroy u.ps:K2_DestroyActor()
        if b.scores and psKey then b.scores[psKey]=nil end
        pcall(function() ps:K2_DestroyActor() end)
        local stillInPA=obj(st) and read(function() return index(st.PlayerArray,ps)~=nil end,false) or false
        if stillInPA and obj(st) then
            pcall(removeFromArray,st.PlayerArray,ps)
            stillInPA=read(function() return index(st.PlayerArray,ps)~=nil end,false)
        end
        if b.roster and psKey then
            if not stillInPA then
                b.roster[psKey]=nil
            else
                b.retiringPS=b.retiringPS or {}
                b.retiringPS[psKey]=ps
            end
        end
    end
    -- 4. Remove u.ai from gm.BotControllers and pool for reuse (or destroy excess via SetLifeSpan(0.01))
    if obj(ai) and kind(ai,"/Script/HLL.ShooterAIController") and not kind(ai,"/Script/Engine.PlayerController") then
        pushAIPool(b,u.team,ai)
    end
    -- 5. Reset slot completely so re-enabling transitions cleanly through birth()
    u.pawn=nil;u.body=nil;u.deadBody=nil;u.ps=nil;u.ai=nil;u.owner=nil
    u.alive=false;u.member=false;u.enabled=false;u.pendingRetire=nil;u.phase="retired";u.life=0;u.faults=0
    u.weapon=nil;u.spawnedGun=nil;u.black=nil;u.blackReady=nil
    u.lifeHUD=nil;u.hurtPending=nil;u.strideProbe=nil
    u.pos=nil;u.prevPos=nil;u.row=nil;u.controllerRow=nil;u.botRow=nil
    u.deployed=nil;u.atTried=nil;u.noHQ=nil;u.busy=nil
    u.checkDress=nil;u.dressRetries=nil;u.dressReport=nil;u.dressProof=nil
    -- 6. Compact dead refs in st.Bots
    if not skipCompact and obj(st) then
        pcall(compactDeadBots,b,st,p)
    end
end
-- Field console & AI Armor Director. All entry points run after the one-human map/authority checks.
local Ops=(function()
    local dir
    local syncTeamBudgets
    local live
    local INV_SLOTS={
        WS_Primary=0,WS_Secondary=1,
        WS_Utility1=2,WS_Utility2=3,WS_Utility3=4,WS_Utility4=5,
        WS_Utility5=6,WS_Utility6=7,WS_Utility7=8,WS_Utility8=9,
        WS_Binoculars=10,WS_Grenade=11
    }
    local defaults={Friendly=25,Enemy=25,Difficulty=140,BotFireRate=100,BotHealth=100,BotRespawn=5,PlayerSpeed=100,God=0,PlayerTankGod=0,Ammo=1,TankAmmo=0,BotAmmo=1,AtAmmo=1,ForbidAiAtWeapons=0,FreeTeamSwitch=1,InstantFreeBuild=1,FreeSatchelPlace=1,Warfare=0,Offensive=0,Skirmish=0,Capture=0,
        TanksEnabled=1,SpgEnabled=1,TankAutoCrew=1,SoloTankMode=0,SoloHullCompass=1,SoloTankAmmoHUD=1,Armor=1,TankRange=300,TankSpawnDist=360,TankIgnoreArmor=0,TankRespawnSec=120,MaxTanksPerTeam=2,MaxTanksGlobal=4,TankTier=0,
        DynamicWeather=0,DynamicWeatherCycleMin=5,
        OffFlankGR=1,OffFlankGRSec=300,DefSpGrRespawn=1,DefSpGrRespawnSec=120,AllowBombTankDestroyGR=1,DefRearGrDist=100,
        QuickLaunchEnabled=1,SkipIntroMovies=1,FactionTeam1=0,FactionTeam2=0,
        ZombieTeam=0,ZombieSpeedPct=125,ZombieCapMult=250,
        TankBattleMode=0,TankBattleBaseTanks=5,TankBattleBaseTanksTeam1=0,TankBattleBaseTanksTeam2=0,TankBattleMaxTanks=0,TankBattleDifficulty=1,FastVehicleRepair=0,
        TankBattleAllowSpg=1,TankBattleAllowRecon=1,TankBattleAllowLight=1,TankBattleAllowMedium=1,TankBattleAllowHeavy=1,
        ArmorBalance=1,BalanceScore=6,FastSeat=1,FreeRoles=1,Commander=1,KeepOP=1,HitSound=1,
        MapEnemyInfantry=1,MapEnemyVehicles=1,MapEnemySpawns=1,AICommander=1,
        AiCmdAllowBomb=1,AiCmdAllowPrecision=1,AiCmdAllowStrafe=1,AiCmdAllowArty=1,
        AiCmdBombCd=0,AiCmdPrecisionCd=0,AiCmdStrafeCd=0,AiCmdArtyCd=0,AiCmdFreq=100,AiCmdMaxStrikes=5,CmdMaxStrikes=5,
        UniformMode=0,BotHeadMode=0,
        GerUniform=0,GerHelmet=0,DakHelmet=0,
        UsUniform=0,UsHelmet=0,
        RusUniform=0,RusHelmet=0,
        GbHelmet=0,GbDesertHelmet=0,
        PerfFarMarkerCull=0,
        ModReskin=1,ModArmor=1,ModBgmVol=45,ModMusicVol=85,ModRadioVol=80,
        LanEnabled=0,LanPort=7777,LanMaxPlayers=16,LanForceSameTeam=1,LanHumanTeam=0,LanHumanReplacesBot=1,PvEServerMode=0}
    local function open(file,mode)
        if not io or not io.open then return end
        if not dir then
            dir=findBotFixDir()
        end
        if dir then return io.open(dir..file,mode or "r") end
    end
    local function write(name,text)
        local f=open(name,"w")
        if f then f:write(text);f:close() end
    end
    local function get(o,key)
        if not obj(o) then return nil end
        return read(function() return o[key] end)
    end
    local function set(o,key,v)
        if not obj(o) then return false end
        local old=get(o,key)
        if type(old)~=type(v) then return false end
        if old==v then return true end
        return read(function() if not obj(o) then return false end; o[key]=v; return o[key]==v end,false)
    end
    local function guard(b,tag,fn,...)
        local ok,err=pcall(fn,...)
        if not ok then once(b,"ops_"..tag,tag.." error "..tostring(err):sub(-210)) end
        return ok
    end
    local function sameWorld(b,o)
        return obj(o) and read(function()return same(o:GetWorld(),b.state:GetWorld())end,false)
    end
    local function info(b,text)
        b.message=tostring(text):gsub("[\r\n|]"," "):sub(1,190)
        note("Panel "..b.message)
    end
    local function settings(b,now)
        if b.opt and now<(b.readAt or 0) then return end
        b.readAt=now+0.75
        local o={Lang="zh-CN",ActiveMod="",EnabledMods="",ModPreset=""}
        for k,v in pairs(defaults) do o[k]=v end
        local parsedKeys=0
        local f=open("solo.ini")
        if f then
            for line in f:lines() do
                local lv=line:match("^Lang=([%w%-]+)")
                if lv then o.Lang=lv; parsedKeys=parsedKeys+1
                else
                    local em=line:match("^EnabledMods=([%w_%-%.,; ]*)")
                    if em~=nil then o.EnabledMods=em; parsedKeys=parsedKeys+1
                    else
                        local am=line:match("^ActiveMod=([%w_%-%.]*)")
                        if am~=nil then o.ActiveMod=am; parsedKeys=parsedKeys+1
                        else
                            local mp=line:match("^ModPreset=([%w_%-]*)")
                            if mp~=nil then o.ModPreset=mp; parsedKeys=parsedKeys+1
                            else
                                local k,n=line:match("^([%a][%w_]*)=(%d+)")
                                if k and defaults[k] and (tonumber(n)<=10000 or (k=="LanPort" and tonumber(n)<=65535)) then
                                    o[k]=tonumber(n)
                                    parsedKeys=parsedKeys+1
                                end
                            end
                        end
                    end
                end
            end
            f:close()
            -- Protect live match state against a transient 0-byte/truncated read while FieldPanel saves solo.ini!
            if parsedKeys==0 and b.opt then
                b.readAt=now+0.25
                return
            end
        else
            -- Protect live match state against a transient Windows sharing violation while FieldPanel swaps solo.ini!
            -- Without this guard, b.opt flashed back to defaults (TankBattleMode=0, Armor=1) for 1 tick and stripped
            -- crew from all AI tanks on the map, leaving empty parked hulls!
            if b.opt then
                b.readAt=now+0.25
                return
            end
            once(b,"noIni","solo.ini unavailable; using defaults")
        end
        if ModHost then
            pcall(ModHost.syncFromIni,dir or findBotFixDir(),o)
            if ModHost.hasConversion and ModHost.manifest then
                if (o.FactionTeam1 or 0)==0 and (ModHost.manifest.baseFacOpt1 or 0)>0 then o.FactionTeam1=ModHost.manifest.baseFacOpt1 end
                if (o.FactionTeam2 or 0)==0 and (ModHost.manifest.baseFacOpt2 or 0)>0 then o.FactionTeam2=ModHost.manifest.baseFacOpt2 end
                o.TankBattleMode=0
                o.ZombieTeam=0
                o.SpgEnabled=0
                if not ModHost.armorEnabled then o.TanksEnabled=0 end
                if ModHost.manifest.disableHeavyAirStrikes then
                    o.AiCmdAllowBomb=0
                    o.AiCmdAllowPrecision=0
                end
            end
        end
        o.Friendly=math.max(0,math.min(9999,math.floor(o.Friendly or 0)))
        o.Enemy=math.max(0,math.min(9999,math.floor(o.Enemy or 0)))
        o.Difficulty=math.max(40,math.min(300,math.floor(o.Difficulty or 140)))
        o.BotFireRate=math.max(25,math.min(300,math.floor(o.BotFireRate or 100)))
        if b.lastBotFireRate~=o.BotFireRate then
            if b.lastBotFireRate~=nil then botFixLog(("BotFireRate updated -> %d%%"):format(o.BotFireRate)) end
            b.lastBotFireRate=o.BotFireRate
        end
        o.TanksEnabled=(o.TanksEnabled~=0) and 1 or 0
        o.SpgEnabled=(o.SpgEnabled~=0) and 1 or 0
        o.TankAutoCrew=(o.TankAutoCrew~=0) and 1 or 0
        o.SoloTankMode=math.max(0,math.min(2,math.floor(o.SoloTankMode or 0)))
        o.DynamicWeather=math.max(0,math.min(3,math.floor(o.DynamicWeather or 0)))
        o.DynamicWeatherCycleMin=math.max(2,math.min(20,math.floor(o.DynamicWeatherCycleMin or 5)))
        o.ForbidAiAtWeapons=(o.ForbidAiAtWeapons~=0) and 1 or 0
        o.PlayerTankGod=(o.PlayerTankGod~=0) and 1 or 0
        o.TankAmmo=math.max(0,math.min(2,math.floor(o.TankAmmo or 0)))
        o.DefSpGrRespawn=(o.DefSpGrRespawn~=0) and 1 or 0
        o.DefSpGrRespawnSec=math.max(30,math.min(900,math.floor(o.DefSpGrRespawnSec or 120)))
        o.AllowBombTankDestroyGR=(o.AllowBombTankDestroyGR~=0) and 1 or 0
        o.DefRearGrDist=math.max(30,math.min(300,math.floor(o.DefRearGrDist or 100)))
        o.FreeTeamSwitch=(o.FreeTeamSwitch~=0) and 1 or 0
        o.InstantFreeBuild=(o.InstantFreeBuild~=0) and 1 or 0
        o.FreeSatchelPlace=(o.FreeSatchelPlace~=0) and 1 or 0
        o.QuickLaunchEnabled=(o.QuickLaunchEnabled~=0) and 1 or 0
        o.SkipIntroMovies=(o.SkipIntroMovies~=0) and 1 or 0
        o.FactionTeam1=math.max(0,math.min(6,math.floor(o.FactionTeam1 or 0)))
        o.FactionTeam2=math.max(0,math.min(6,math.floor(o.FactionTeam2 or 0)))
        o.TankBattleMode=(o.TankBattleMode~=0) and 1 or 0
        o.TankBattleBaseTanks=math.max(1,math.min(999,math.floor(o.TankBattleBaseTanks or 5)))
        local rawT1=math.floor(o.TankBattleBaseTanksTeam1 or 0)
        local rawT2=math.floor(o.TankBattleBaseTanksTeam2 or 0)
        o.TankBattleBaseTanksTeam1=(rawT1>0) and math.max(1,math.min(999,rawT1)) or o.TankBattleBaseTanks
        o.TankBattleBaseTanksTeam2=(rawT2>0) and math.max(1,math.min(999,rawT2)) or o.TankBattleBaseTanks
        o.TankBattleMaxTanks=math.max(0,math.min(999,math.floor(o.TankBattleMaxTanks or 0)))
        o.TankBattleDifficulty=math.max(0,math.min(2,math.floor(o.TankBattleDifficulty or 1)))
        o.TankBattleAllowSpg=(o.TankBattleAllowSpg~=0) and 1 or 0
        o.TankBattleAllowRecon=(o.TankBattleAllowRecon~=0) and 1 or 0
        o.TankBattleAllowLight=(o.TankBattleAllowLight~=0) and 1 or 0
        o.TankBattleAllowMedium=(o.TankBattleAllowMedium~=0) and 1 or 0
        o.TankBattleAllowHeavy=(o.TankBattleAllowHeavy~=0) and 1 or 0
        if (o.TankBattleAllowSpg+o.TankBattleAllowRecon+o.TankBattleAllowLight+o.TankBattleAllowMedium+o.TankBattleAllowHeavy)==0 then
            o.TankBattleAllowSpg=1;o.TankBattleAllowRecon=1;o.TankBattleAllowLight=1;o.TankBattleAllowMedium=1;o.TankBattleAllowHeavy=1
        end
        local tbTypeMask=o.TankBattleAllowSpg*1+o.TankBattleAllowRecon*2+o.TankBattleAllowLight*4+o.TankBattleAllowMedium*8+o.TankBattleAllowHeavy*16
        o.FastVehicleRepair=(o.FastVehicleRepair~=0) and 1 or 0
        o.ZombieTeam=(o.TankBattleMode==0 and (o.ZombieTeam==1 or o.ZombieTeam==2)) and o.ZombieTeam or 0
        o.ZombieSpeedPct=math.max(80,math.min(200,math.floor(o.ZombieSpeedPct or 125)))
        o.ZombieCapMult=math.max(100,math.min(500,math.floor(o.ZombieCapMult or 250)))
        if b.lastTankBattleMode~=o.TankBattleMode or b.lastTankBattleBaseTanks~=o.TankBattleBaseTanks
            or b.lastTankBattleBaseTanksTeam1~=o.TankBattleBaseTanksTeam1
            or b.lastTankBattleBaseTanksTeam2~=o.TankBattleBaseTanksTeam2
            or b.lastTankBattleMaxTanks~=o.TankBattleMaxTanks or b.lastTankBattleDifficulty~=o.TankBattleDifficulty
            or b.lastTankBattleTypeMask~=tbTypeMask or b.lastFastVehicleRepair~=o.FastVehicleRepair then
            if b.lastTankBattleMode~=nil or o.TankBattleMode==1 or o.FastVehicleRepair==1 then
                botFixLog(("[TANK-BATTLE-MODE] TankBattleMode=%d BaseTanks=%d(T1=%d,T2=%d) MaxTanks=%d(0=Inf) Diff=%d Types=%d(spg=%d,rec=%d,L=%d,M=%d,H=%d) FastVehicleRepair=%d (effFastRepair=%d)"):format(
                    o.TankBattleMode,o.TankBattleBaseTanks,o.TankBattleBaseTanksTeam1,o.TankBattleBaseTanksTeam2,
                    o.TankBattleMaxTanks,o.TankBattleDifficulty,
                    tbTypeMask,o.TankBattleAllowSpg,o.TankBattleAllowRecon,o.TankBattleAllowLight,o.TankBattleAllowMedium,o.TankBattleAllowHeavy,
                    o.FastVehicleRepair,(o.FastVehicleRepair==1 or o.TankBattleMode==1) and 1 or 0))
            end
            local tbChanged=(b.lastTankBattleMode~=o.TankBattleMode)
            local typesChanged=(b.lastTankBattleTypeMask~=nil and b.lastTankBattleTypeMask~=tbTypeMask)
            b.lastTankBattleMode=o.TankBattleMode
            b.lastTankBattleBaseTanks=o.TankBattleBaseTanks
            b.lastTankBattleBaseTanksTeam1=o.TankBattleBaseTanksTeam1
            b.lastTankBattleBaseTanksTeam2=o.TankBattleBaseTanksTeam2
            b.lastTankBattleMaxTanks=o.TankBattleMaxTanks
            b.lastTankBattleDifficulty=o.TankBattleDifficulty
            b.lastTankBattleTypeMask=tbTypeMask
            b.lastFastVehicleRepair=o.FastVehicleRepair
            if typesChanged then b.tbTypesDirty=true; b.fleetDue=0 end
            if tbChanged then
                b.fleetDue=0;b.reinforce1=0;b.reinforce2=0
                b.tbEnforceAt=0;b.tbPlanAt=0;b.tbDeadQueue={[1]={},[2]={}}
            end
        end
        if b.lastZombieTeam~=o.ZombieTeam or b.lastZombieCapMult~=o.ZombieCapMult or b.lastZombieSpeedPct~=o.ZombieSpeedPct then
            if b.lastZombieTeam~=nil or o.ZombieTeam~=0 then
                botFixLog(("[ZOMBIE-MODE] ZombieTeam=%d ZombieSpeedPct=%d%% ZombieCapMult=%d%%"):format(
                    o.ZombieTeam,o.ZombieSpeedPct,o.ZombieCapMult))
            end
            b.lastZombieTeam=o.ZombieTeam
            b.lastZombieCapMult=o.ZombieCapMult
            b.lastZombieSpeedPct=o.ZombieSpeedPct
            b.zombieEnforceAt=0
        end
        o.Armor=math.min(6,o.Armor);o.TankRange=math.max(30,math.min(o.TankRange,800))
        o.TankSpawnDist=math.max(150,math.min(600,math.floor(o.TankSpawnDist or 360)))
        o.TankIgnoreArmor=(o.TankIgnoreArmor~=0) and 1 or 0
        o.TankRespawnSec=math.max(15,math.min(600,math.floor(o.TankRespawnSec or 120)))
        o.MaxTanksPerTeam=math.max(0,math.min(10,math.floor(o.MaxTanksPerTeam or 2)))
        o.MaxTanksGlobal=math.max(0,math.min(16,math.floor(o.MaxTanksGlobal or 4)))
        o.TankTier=math.max(0,math.min(6,math.floor(o.TankTier or 0)))
        o.OffFlankGR=(o.OffFlankGR~=0) and 1 or 0
        o.OffFlankGRSec=math.max(30,math.min(900,math.floor(o.OffFlankGRSec or 300)))
        o.LanEnabled=(o.LanEnabled~=0) and 1 or 0
        o.PvEServerMode=(o.PvEServerMode~=0) and 1 or 0
        if os and os.getenv and os.getenv("HLL_PVE_SERVER")=="1" then o.PvEServerMode=1;o.LanEnabled=1 end
        o.LanPort=math.max(1024,math.min(65535,math.floor(o.LanPort or 7777)))
        o.LanMaxPlayers=math.max(2,math.min(32,math.floor(o.LanMaxPlayers or 16)))
        o.LanForceSameTeam=(o.LanForceSameTeam~=0) and 1 or 0
        o.LanHumanTeam=math.max(0,math.min(2,math.floor(o.LanHumanTeam or 0)))
        o.LanHumanReplacesBot=(o.LanHumanReplacesBot~=0) and 1 or 0
        if b.lastTankSpawnDist~=o.TankSpawnDist then
            if b.lastTankSpawnDist~=nil then botFixLog(("TankSpawnDist updated -> %dm"):format(o.TankSpawnDist)) end
            b.lastTankSpawnDist=o.TankSpawnDist
        end
        if b.lastTankIgnoreArmor~=o.TankIgnoreArmor then
            if b.lastTankIgnoreArmor~=nil then botFixLog(("TankIgnoreArmor updated -> %d"):format(o.TankIgnoreArmor)) end
            b.lastTankIgnoreArmor=o.TankIgnoreArmor
        end
        if b.lastTankRespawnSec~=o.TankRespawnSec then
            local changed=(b.lastTankRespawnSec~=nil)
            b.lastTankRespawnSec=o.TankRespawnSec
            if changed then
                for t=1,2 do
                    local rf=b["reinforce"..t]
                    if rf and rf>now+o.TankRespawnSec then b["reinforce"..t]=now+o.TankRespawnSec end
                    local srf=b["spgReinforce"..t]
                    if srf and srf>now+o.TankRespawnSec then b["spgReinforce"..t]=now+o.TankRespawnSec end
                end
                botFixLog(("TankRespawnSec updated -> %ds"):format(o.TankRespawnSec))
            end
        end
        if b.lastSpgEnabled~=o.SpgEnabled then
            if b.lastSpgEnabled~=nil then botFixLog(("SpgEnabled updated -> %d"):format(o.SpgEnabled)) end
            b.lastSpgEnabled=o.SpgEnabled
        end
        if b.lastMaxTanksPerTeam~=o.MaxTanksPerTeam then
            if b.lastMaxTanksPerTeam~=nil then botFixLog(("MaxTanksPerTeam updated -> %d"):format(o.MaxTanksPerTeam)) end
            b.lastMaxTanksPerTeam=o.MaxTanksPerTeam
        end
        if b.lastMaxTanksGlobal~=o.MaxTanksGlobal then
            if b.lastMaxTanksGlobal~=nil then botFixLog(("MaxTanksGlobal updated -> %d"):format(o.MaxTanksGlobal)) end
            b.lastMaxTanksGlobal=o.MaxTanksGlobal
        end
        if b.lastTankTier~=o.TankTier then
            if b.lastTankTier~=nil then botFixLog(("TankTier updated -> %d"):format(o.TankTier)) end
            b.lastTankTier=o.TankTier
        end
        if b.lastOffFlankGR~=o.OffFlankGR then
            if b.lastOffFlankGR~=nil then botFixLog(("OffFlankGR updated -> %d"):format(o.OffFlankGR)) end
            b.lastOffFlankGR=o.OffFlankGR
        end
        if b.lastOffFlankGRSec~=o.OffFlankGRSec then
            if b.lastOffFlankGRSec~=nil then botFixLog(("OffFlankGRSec updated -> %ds"):format(o.OffFlankGRSec)) end
            b.lastOffFlankGRSec=o.OffFlankGRSec
        end
        if b.lastForbidAiAtWeapons~=o.ForbidAiAtWeapons then
            if b.lastForbidAiAtWeapons~=nil then botFixLog(("ForbidAiAtWeapons updated -> %d"):format(o.ForbidAiAtWeapons)) end
            b.lastForbidAiAtWeapons=o.ForbidAiAtWeapons
        end
        if b.lastDefSpGrRespawn~=o.DefSpGrRespawn then
            if b.lastDefSpGrRespawn~=nil then botFixLog(("DefSpGrRespawn updated -> %d"):format(o.DefSpGrRespawn)) end
            b.lastDefSpGrRespawn=o.DefSpGrRespawn
        end
        if b.lastDefSpGrRespawnSec~=o.DefSpGrRespawnSec then
            if b.lastDefSpGrRespawnSec~=nil then botFixLog(("DefSpGrRespawnSec updated -> %ds"):format(o.DefSpGrRespawnSec)) end
            b.lastDefSpGrRespawnSec=o.DefSpGrRespawnSec
        end
        if b.lastAllowBombTankDestroyGR~=o.AllowBombTankDestroyGR then
            if b.lastAllowBombTankDestroyGR~=nil then botFixLog(("AllowBombTankDestroyGR updated -> %d"):format(o.AllowBombTankDestroyGR)) end
            b.lastAllowBombTankDestroyGR=o.AllowBombTankDestroyGR
        end
        if b.lastDefRearGrDist~=o.DefRearGrDist then
            if b.lastDefRearGrDist~=nil then botFixLog(("DefRearGrDist updated -> %dm"):format(o.DefRearGrDist)) end
            b.lastDefRearGrDist=o.DefRearGrDist
        end
        local facSig=tostring(o.FactionTeam1)..":"..tostring(o.FactionTeam2)
        if b.lastFactionSig~=facSig then
            local changed=(b.lastFactionSig~=nil)
            b.lastFactionSig=facSig
            if changed then
                b.opt=o
                b.atLoadoutRes={}
                b.preloadedLoadoutSig=nil
                pcall(preloadTargetFactionLoadouts,b,b.map)
                botFixLog(("CustomFactions updated -> Team1=%d(%s) Team2=%d(%s)"):format(
                    o.FactionTeam1,effectiveFactionInfo({opt=o,map=b.map},1).name,
                    o.FactionTeam2,effectiveFactionInfo({opt=o,map=b.map},2).name))
                b.prewarmQueue=Looks.collectActivePaths(b,b.map)
                b.prewarmIdx=1
                for _,u in ipairs(b.slots or {}) do
                    u.outfit=nil;u.dressRetries=0;u.dressProof=nil;u.checkDress=0
                end
            end
        end
        o.ArmorBalance=(o.ArmorBalance~=0) and 1 or 0
        o.BalanceScore=math.max(3,math.min(12,math.floor(o.BalanceScore or 6)))
        if b.lastArmorBalance~=o.ArmorBalance then
            local changed=(b.lastArmorBalance~=nil)
            b.lastArmorBalance=o.ArmorBalance
            if changed then
                botFixLog(("ArmorBalance updated -> %d"):format(o.ArmorBalance))
                if o.ArmorBalance==0 then
                    local bf=open("armor_balance.txt")
                    if bf then
                        local raw=bf:read("*l")
                        bf:close()
                        local seq=raw and raw:match("^(%d+)|")
                        if seq then b.lastBalanceSeq=seq end
                    end
                    write("armor_balance.txt","")
                else
                    b.lastBalanceSeq=nil
                    b.fleetDue=0
                end
            end
        end
        if b.lastBalanceScore~=o.BalanceScore then
            if b.lastBalanceScore~=nil then
                botFixLog(("BalanceScore updated -> %d"):format(o.BalanceScore))
            end
            b.lastBalanceScore=o.BalanceScore
        end
        o.Ammo=math.max(0,math.min(2,o.Ammo or 1))
        o.BotAmmo=math.max(0,math.min(2,o.BotAmmo or 1))
        o.AtAmmo=math.max(0,math.min(2,o.AtAmmo or 1))
        o.MapEnemyInfantry=(o.MapEnemyInfantry~=0) and 1 or 0
        if b.lastMapEnemyInfantry~=o.MapEnemyInfantry then
            if b.lastMapEnemyInfantry~=nil then botFixLog(("MapEnemyInfantry updated -> %d"):format(o.MapEnemyInfantry)) end
            b.lastMapEnemyInfantry=o.MapEnemyInfantry
        end
        o.MapEnemyVehicles=(o.MapEnemyVehicles~=0) and 1 or 0
        o.MapEnemySpawns=(o.MapEnemySpawns~=0) and 1 or 0
        o.AICommander=(o.AICommander~=0) and 1 or 0
        o.AiCmdAllowBomb=(o.AiCmdAllowBomb~=0) and 1 or 0
        o.AiCmdAllowPrecision=(o.AiCmdAllowPrecision~=0) and 1 or 0
        o.AiCmdAllowStrafe=(o.AiCmdAllowStrafe~=0) and 1 or 0
        o.AiCmdAllowArty=(o.AiCmdAllowArty~=0) and 1 or 0
        o.AiCmdBombCd=math.max(0,math.min(1200,o.AiCmdBombCd or 0))
        o.AiCmdPrecisionCd=math.max(0,math.min(1200,o.AiCmdPrecisionCd or 0))
        o.AiCmdStrafeCd=math.max(0,math.min(1200,o.AiCmdStrafeCd or 0))
        o.AiCmdArtyCd=math.max(0,math.min(1200,o.AiCmdArtyCd or 0))
        o.AiCmdFreq=math.max(25,math.min(300,o.AiCmdFreq or 100))
        o.AiCmdMaxStrikes=math.max(1,math.min(50,math.floor(o.AiCmdMaxStrikes or 5)))
        o.CmdMaxStrikes=math.max(1,math.min(50,math.floor(o.CmdMaxStrikes or 5)))
        if b.lastCmdMaxStrikes~=o.CmdMaxStrikes then
            if b.lastCmdMaxStrikes~=nil then
                botFixLog(("CmdMaxStrikes updated -> %d"):format(o.CmdMaxStrikes))
            end
            b.lastCmdMaxStrikes=o.CmdMaxStrikes
        end
        o.BotRespawn=math.max(1,math.min(60,math.floor(o.BotRespawn or 5)))
        o.Warfare=math.max(0,math.min(360,math.floor(o.Warfare or 0)))
        o.Offensive=math.max(0,math.min(180,math.floor(o.Offensive or 0)))
        o.Skirmish=math.max(0,math.min(180,math.floor(o.Skirmish or 0)))
        o.UniformMode=math.max(0,math.min(1,math.floor(o.UniformMode or 0)))
        o.BotHeadMode=math.max(0,math.min(6,math.floor(o.BotHeadMode or 0)))
        o.GerUniform=math.max(0,math.min(6,math.floor(o.GerUniform or 0)))
        o.GerHelmet=math.max(0,math.min(8,math.floor(o.GerHelmet or 0)))
        o.DakHelmet=math.max(0,math.min(3,math.floor(o.DakHelmet or 0)))
        o.UsUniform=math.max(0,math.min(5,math.floor(o.UsUniform or 0)))
        o.UsHelmet=math.max(0,math.min(6,math.floor(o.UsHelmet or 0)))
        o.RusUniform=math.max(0,math.min(9,math.floor(o.RusUniform or 0)))
        o.RusHelmet=math.max(0,math.min(6,math.floor(o.RusHelmet or 0)))
        o.GbHelmet=math.max(0,math.min(2,math.floor(o.GbHelmet or 0)))
        o.GbDesertHelmet=math.max(0,math.min(2,math.floor(o.GbDesertHelmet or 0)))
        o.PerfFarMarkerCull=(o.PerfFarMarkerCull~=0) and 1 or 0
        cfg.respawn=o.BotRespawn
        if b.lastBotRespawn~=o.BotRespawn then
            local changed=(b.lastBotRespawn~=nil)
            b.lastBotRespawn=o.BotRespawn
            for _,u in ipairs(b.slots) do
                if u.enabled and not u.alive and u.nextLife and u.nextLife>now+cfg.respawn then
                    u.nextLife=now+cfg.respawn
                end
            end
            if changed then botFixLog(("BotRespawn updated -> %ds"):format(cfg.respawn)) end
        end
        local uniformSig=table.concat({o.UniformMode,o.BotHeadMode,o.GerUniform,o.GerHelmet,o.DakHelmet,o.UsUniform,o.UsHelmet,o.RusUniform,o.RusHelmet,o.GbHelmet,o.GbDesertHelmet},":")
        if b.uniformSig~=nil and b.uniformSig~=uniformSig then
            b.uniformSig=uniformSig
            b.opt=o
            pcall(preloadTargetFactionLoadouts,b,b.map)
            b.prewarmQueue=Looks.collectActivePaths(b,b.map)
            b.prewarmIdx=1
            local reapplied=0
            for _,u in ipairs(b.slots) do
                u.outfit=nil;u.dressRetries=0;u.dressProof=nil;u.checkDress=0
                if u.alive and liveObj(b,u.pawn) then
                    local okP,of=pcall(Looks.plan,b,u,b.map)
                    if okP and of then
                        local okA=pcall(Looks.apply,u.pawn,of,b,false,true)
                        if okA then
                            reapplied=reapplied+1
                            if ModHost and ModHost.active then pcall(ModHost.stylePawn,b.state,u.pawn,u.team,false) end
                        end
                    end
                end
            end
            botFixLog(("UniformConfig updated sig=%s reapplied=%d"):format(uniformSig,reapplied))
        elseif b.uniformSig==nil then
            b.uniformSig=uniformSig
        end
        if not b.stamp then
            b.stamp=tostring(os.time()).."-"..tostring(b.world):gsub("%D",""):sub(-8)
            b.scores={};b.vehicles={};b.seats={};b.models={};b.bays={};b.classes={}
            b.message="Ready";b.ack="0";b.seenCmd={}
            local m=open("vehicles.tsv")
            if m then
                for line in m:lines() do
                    local key,kind,t=line:match("^(%S+)%s+(%w+)%s+(%d+)")
                    if key then b.models[key:lower()]={family=kind,team=tonumber(t)} end
                end
                m:close()
            end
            m=open("bays.tsv")
            if m then
                for line in m:lines() do
                    local map,t,x,y,z,angle=line:match("^(%S+)%s+(%d+)%s+(%-?%d+)%s+(%-?%d+)%s+(%-?%d+)%s+(%-?%d+)")
                    if map==b.map then b.bays[#b.bays+1]={team=tonumber(t),at=v3(tonumber(x),tonumber(y),tonumber(z)),yaw=math.rad(tonumber(angle))} end
                end
                m:close()
            end
            b.opt=o
            pcall(preloadTargetFactionLoadouts,b,b.map)
            b.prewarmQueue=Looks.collectActivePaths(b,b.map)
            b.prewarmIdx=1
        else
            b.opt=o
        end
        syncTeamBudgets(b,now)
        -- Sweep any delayed PlayerState removals queued by retireSlotFull
        if b.retiringPS and obj(b.state) then
            for psKey,rps in pairs(b.retiringPS) do
                if not obj(rps) or not read(function() return index(b.state.PlayerArray,rps)~=nil end,false) then
                    if b.roster then b.roster[psKey]=nil end
                    if b.scores then b.scores[psKey]=nil end
                    b.retiringPS[psKey]=nil
                else
                    pcall(removeFromArray,b.state.PlayerArray,rps)
                    if not read(function() return index(b.state.PlayerArray,rps)~=nil end,false) then
                        if b.roster then b.roster[psKey]=nil end
                        if b.scores then b.scores[psKey]=nil end
                        b.retiringPS[psKey]=nil
                    end
                end
            end
        end
        -- Match timers (Warfare/Offensive/Skirmish) are authoritatively controlled in C++ HLLBotFix (DefaultTimer hook).
        if o.FreeRoles==1 and b.forcedRole and b.pc:IsDeploymentScreenVisible() then
            local ps=b.pc.PlayerState
            if ps.PlayingState==0 and ps:GetPlayerRole()~=b.forcedRole then
                ps:SetPlayerRole(b.forcedRole)
            end
        end
    end
    local function isAutoTestSpeedActive(b,now)
        if not autoTestArmed and not autoTestEnv and not (session and session.autoTest) then return false end
        local c=(os and os.clock) and os.clock() or now
        if b.autoSpeedAt and c<b.autoSpeedAt then return b.autoSpeedOn==true end
        b.autoSpeedAt=c+2.0
        local f=open("autotest_speed.txt","r")
        if f then f:close();b.autoSpeedOn=true
        else b.autoSpeedOn=false end
        return b.autoSpeedOn
    end
    local function estimateSectorHalfExtentCm(b)
        local minStep=1e9
        local rows=b.rows or {}
        for i=1,#rows do
            local ci=rows[i].center
            if ci and (ci.X~=0 or ci.Y~=0) then
                for j=i+1,#rows do
                    local cj=rows[j].center
                    if cj and (cj.X~=0 or cj.Y~=0) then
                        local dAxis=math.max(math.abs(ci.X-cj.X),math.abs(ci.Y-cj.Y))
                        if dAxis>=18000 and dAxis<=60000 and dAxis<minStep then minStep=dAxis end
                    end
                end
            end
        end
        if minStep<80000 then return minStep*0.5 end
        return 20000
    end
    local function isPosInSectorBlueRedZone(pos,row,halfExt)
        if not pos or not row then return false end
        local h=math.max(12000,math.min(30000,halfExt or 20000))
        if row.center and (row.center.X~=0 or row.center.Y~=0) then
            if math.abs(pos.X-row.center.X)<=h and math.abs(pos.Y-row.center.Y)<=h then
                return true
            end
        end
        return row.at and dist(pos,row.at)<=h or false
    end
    local function capture(b,now)
        -- Tank Battle Mode: native C++ 60Hz blue/red sector strip capture & CaptureSector flip runs in dllmain.cpp.
        if isTankBattleMode(b) then
            b.tbLastCapAt=nil
            return
        end
        b.tbLastCapAt=nil
        local gmTypeCap=b.state and read(function() return b.state.GameModeType end,0) or 0
        local isOff=(gmTypeCap==3) or (b.director and b.director.isOffensive) or (b.map and b.map:lower():find("_off",1,true)~=nil)
        local isWarfareFast=(not isOff) and ((gmTypeCap==1) or (b.map and b.map:lower():find("_warfare",1,true)~=nil)) and isAutoTestSpeedActive(b,now)
        local zTeam=(b.opt and (b.opt.ZombieTeam==1 or b.opt.ZombieTeam==2)) and b.opt.ZombieTeam or 0
        local zCapMult=(zTeam~=0 and b.opt and (b.opt.ZombieCapMult or 250)>100) and ((b.opt.ZombieCapMult or 250)*0.01) or 1.0
        local wantBaseCap=(b.opt.Capture>=1 and (isOff or isWarfareFast))
        if not wantBaseCap and zCapMult<=1.001 then b.capSample=nil;return end
        if isWarfareFast and not b.warfareFastCapLogged then
            b.warfareFastCapLogged=true
            botFixLog(("AutoTest Warfare fast capture active: Capture=%ds"):format(b.opt.Capture))
        end
        if now<(b.nextCap or 0) then return end
        b.nextCap=now+.12
        local a=b.state.m_sectors
        local nextSet={}
        for i=1,nitems(a,128) do
            local s=a[i]
            if s.bInPlay and (s.SecondsLeftTillCapProtectionOff or 0)<=0 then
                for team,key in ipairs({"CaptureProgressAxis","CaptureProgressAllies"}) do
                    local legal=team==1 and s.bCanBeCapturedByAxisTeam or team==2 and s.bCanBeCapturedByAlliedTeam
                    local value=s[key]
                    local k=s.SectorIndex*3+team
                    local prev=b.capSample and b.capSample[k]
                    if legal and s.OwningTeam~=team and type(value)=="number" and value>=0 and value<1 then
                        local at=now
                        if prev and prev.owner==s.OwningTeam and value>0 then
                            if value>prev.value+.000001 and value-prev.value<.12 then
                                local dt=math.min(1.5,now-prev.at)
                                local newVal=value
                                if wantBaseCap then
                                    local baseTarget=math.min(.99999,prev.value+dt/math.max(1,b.opt.Capture))
                                    if baseTarget>newVal then newVal=baseTarget end
                                end
                                if team==zTeam and zCapMult>1.001 then
                                    local nativeDelta=value-prev.value
                                    local zTarget=math.min(.99999,value+nativeDelta*(zCapMult-1.0))
                                    if wantBaseCap then
                                        local zFastTarget=math.min(.99999,prev.value+(dt/math.max(1,b.opt.Capture))*zCapMult)
                                        if zFastTarget>zTarget then zTarget=zFastTarget end
                                    end
                                    if zTarget>newVal then newVal=zTarget end
                                    local bucket=math.floor(newVal*4)
                                    local logK="zCapLog_"..tostring(s.SectorIndex).."_"..tostring(bucket)
                                    if bucket>=1 and not b[logK] then
                                        b[logK]=true
                                        botFixLog(("[ZOMBIE-CAP] sector=%d team=%d mult=%.2fx prog=%.3f->%.3f"):format(
                                            s.SectorIndex,team,zCapMult,value,newVal))
                                    end
                                end
                                if newVal>value then
                                    s[key]=newVal
                                    value=s[key]
                                end
                            elseif math.abs(prev.value-value)<.000001 then at=math.max(prev.at,now-1) end
                        end
                        nextSet[k]={value=value,at=at,owner=s.OwningTeam}
                    end
                end
            end
        end
        b.capSample=nextSet
    end
    local function row(b,ps)
        local k=id(ps)
        if not k then return end
        local r=b.scores[k]
        if not r then
            r={key=k,team=who(ps),name=(k==b.human and "PLAYER" or (b.roster[k] and b.roster[k].tag or "BOT")),
                kills=tonumber(get(ps,"NumKills")) or 0,deaths=tonumber(get(ps,"NumDeaths")) or 0,score=tonumber(get(ps,"Score")) or 0}
            b.scores[k]=r
        end
        return r
    end
    local function creditKill(b,killer,victimTeam)
        if not obj(killer) then return end
        local kt=who(killer)
        if kt==0 or kt==victimTeam then return end
        local k=row(b,killer)
        if not k then return end
        k.kills=math.max(k.kills+1,(tonumber(get(killer,"NumKills")) or 0)+1)
        k.score=math.max(k.score+10,k.kills*10,tonumber(get(killer,"Score")) or 0)
        set(killer,"NumKills",k.kills)
        set(killer,"Score",k.score)
        pcall(function()
            local cur=killer.CurrentLifeScoreData
            if cur and type(cur.Combat)=="number" and cur.Combat<k.score then cur.Combat=k.score end
        end)
    end
    local function attacker(b,p)
        if not liveObj(b,p) then return end
        local source=read(function()return p.LastHealthDeltaInfo.PawnInstigator end)
        local causer=get(p,"LastDamageCauser")
        local causerLive=liveObj(b,causer)
        if causerLive and b.vehicles and b.vehicles[id(causer)] then
            local vc=b.vehicles[id(causer)]
            if vc.killerPS and liveObj(b,vc.killerPS) then return vc.killerPS end
        end
        local inst=causerLive and read(function()return causer:GetInstigator()end,false) or false
        local myPawn=causerLive and (get(causer,"MyPawn") or false) or false
        local own=causerLive and read(function()return causer:GetOwner()end,false) or false
        for _,c in ipairs({source or false,causerLive and causer or false,inst,myPawn,own,get(p,"LastHitBy") or false}) do
            if liveObj(b,c) then
                if kind(c,"/Script/HLL.ShooterPlayerState") and (id(c)==b.human or b.roster[id(c)]) then return c end
                local ps=get(c,"PlayerState")
                if not liveObj(b,ps) then ps=read(function()return c:GetController().PlayerState end) end
                if liveObj(b,ps) and (id(ps)==b.human or b.roster[id(ps)]) then return ps end
                if b.pawnOwners and b.pawnOwners[id(c)] then return b.pawnOwners[id(c)] end
            end
        end
    end
    local function death(b,p,ps,life,now)
        if not life or life.scored then return end
        life.scored=true
        local r=row(b,ps)
        if not r then return end
        r.deaths=math.max(r.deaths+1,(tonumber(get(ps,"NumDeaths")) or 0)+1)
        set(ps,"NumDeaths",r.deaths)
        local killer=attacker(b,p)
        if not obj(killer) and life.hitAt and now-life.hitAt<6 then killer=life.hitBy end
        once(b,"credit"..tostring(id(killer) or ""),"death "..r.name.." source="..short(killer).." causer="..short(get(p,"LastDamageCauser")))
        creditKill(b,killer,r.team)
    end
    local function sound(b,p,now)
        -- When HLLBotFix C++ is active, native AShooterCharacter::OnRep_LastHealthDeltaInfo (0x00BDDA60)
        -- plays authentic HLL bullet-impact audio directly from DamageSounds (+0xD40).
        if b.nativeFix then return end
        if b.opt.HitSound~=1 or now<(b.sfxAt or 0) then return end
        b.sfxAt=now+.10
        local dt=get(p,"LastDamageType")
        if type(dt)=="number" and dt>0 and (dt<7 or dt>9) then return end
        local cue
        pcall(function()
            p.DamageSounds:ForEach(function(key,value)
                local typ=key:get()
                local v=value:get()
                if kind(v,"/Script/Engine.SoundBase") and (typ==dt or (not cue and (typ==7 or typ==8 or typ==9))) then cue=v end
            end)
        end)
        if not obj(cue) then cue=get(b.pc,"BodyNotifySound") end
        if kind(cue,"/Script/Engine.SoundBase") then
            local audio=b.game:SpawnSound2D(b.pc,cue,.92,1.0,0,nil,false,true)
            if obj(audio) then once(b,"damageAudio","impact cue "..short(cue));return end
        end
    end
    local function player(b,now)
        local ps=b.pc.PlayerState
        local p=b.pc:K2_GetPawn()
        local life=b.humanLife
        if life and not life.scored and (not obj(life.pawn) or (kind(life.pawn,"/Script/HLL.ShooterCharacter")
            and (life.pawn:GetHealthState()~=2 or life.pawn:GetCurrentHealth()<=0))) then
            if obj(life.pawn) and kind(life.pawn,"/Script/HLL.ShooterCharacter") then
                if life.last>0 then guard(b,"impact",sound,b,life.pawn,now) end
                death(b,life.pawn,ps,life,now)
            end
        end
        if not kind(p,"/Script/HLL.ShooterCharacter") or not same(p.PlayerState,ps) or p:GetHealthState()~=2 then return end
        local hp=p:GetCurrentHealth()
        if not life or life.key~=id(p) or life.scored then
            life={key=id(p),pawn=p,last=hp,canDamage=get(p,"bCanBeDamaged")}
            b.humanLife=life;row(b,ps)
        end
        if b.opt.God==1 then
            if p.bCanBeDamaged then p.bCanBeDamaged=false;life.god=true end
            if hp<100 then pcall(function() p.CurrentHealth=100 end) end
        elseif life.god then p.bCanBeDamaged=true;life.god=nil end
        if hp<life.last then
            life.hitBy=attacker(b,p);life.hitAt=now
            guard(b,"impact",sound,b,p,now)
        end
        life.last=hp
        -- Zombie Mod: if human player plays on the Zombie team, enforce melee-only & no vehicles!
        local humanTeam=who(ps)
        if isZombieTeam(b,humanTeam) then
            if read(function() return p:IsSeated() end,false) then
                pcall(function() p:ExitCurrentSeat() end)
            end
            if now>=(b.humanZombieEnforceAt or 0) then
                b.humanZombieEnforceAt=now+1.0
                local inv=p.Inventory
                local cnt=nitems(inv,32)
                local meleeW=nil
                local hasNonMelee=false
                for i=1,cnt do
                    local iw=inv[i]
                    if obj(iw) and kind(iw,"/Script/HLL.ShooterWeapon") then
                        if Looks.isMeleeWeaponKey(extractWeaponKey(iw)) then
                            meleeW=meleeW or iw
                        else
                            hasNonMelee=true
                        end
                    end
                end
                if not obj(meleeW) then
                    local fi=effectiveFactionInfo(b,humanTeam,b.map)
                    local pos=loc(p)
                    if pos then
                        local pose=trans(pos,0)
                        meleeW=spawnRoleWeaponForBot(b,{num=0,team=humanTeam},b.game,b.gm,pose,p,Looks.meleeWeaponCandidates(fi))
                    end
                end
                if obj(meleeW) and (hasNonMelee or not same(p.CurrentWeapon,meleeW)) then
                    for i=1,cnt do
                        local iw=inv[i]
                        if obj(iw) and not same(iw,meleeW) then
                            inv[i]=nil
                            pcall(function() iw:SetActorHiddenInGame(true); iw:K2_DestroyActor() end)
                        end
                    end
                    local idx1=(b.primary or 0)+1
                    inv[idx1]=meleeW
                    pcall(function() p:EquipSlot(b.primary or 0,false,false) end)
                    if not same(p.CurrentWeapon,meleeW) then
                        pcall(function() p.CurrentWeapon=meleeW; p:OnRep_CurrentWeapon(nil) end)
                    end
                end
            end
        end
    end

    local function all(name)
        return read(function()return FindAllOf(name)end) or {}
    end
    local function model(a)
        return read(function()return short(a:GetClass()):lower()end,"")
    end
    local function ensureAssetPaths(b)
        b.paths=b.paths or {}
        if not b.packagesLoaded then
            local f=open("packages.tsv")
            if f then
                local added=0
                for line in f:lines() do
                    local k,pkg=line:match("^([^\t]+)\t([^\r\n]+)$")
                    if k and pkg and pkg~="" then
                        b.paths[k:lower()]=pkg
                        added=added+1
                    end
                end
                f:close()
                if added>0 then
                    b.packagesLoaded=true
                    note("Indexed cooked vehicle/weapon Blueprint packages="..added)
                end
            end
        end
        if not b.registryTried then
            b.registryTried=true
            local reg=StaticFindObject("/Script/AssetRegistry.Default__AssetRegistryHelpers")
            if obj(reg) then
                pcall(function()
                    local registry=reg:GetAssetRegistry()
                    for _,folderPath in ipairs({"/Game/Blueprints/Vehicles","/Game/Blueprints/Weapons"}) do
                        local rows={}
                        registry:GetAssetsByPath(FName(folderPath,1),rows,true,false)
                        for i=1,(type(rows)=="table" and #rows or 0) do
                            local v=rows[i]
                            local an=read(function()return v.AssetName:ToString():lower()end)
                            local pk=read(function()return v.PackageName:ToString()end)
                            if an and pk and pk~="" then
                                local ck=an:sub(-2)=="_c" and an or (an.."_c")
                                b.paths[ck]=pk
                            end
                        end
                    end
                end)
            end
        end
        return b.paths
    end
    local function scanClasses(b,now,force)
        ensureAssetPaths(b)
        if b.classesScannedOnce and not force then return end
        b.classesScannedOnce=true
        local count=0
        local list=read(function()return FindObjects(0,"BlueprintGeneratedClass",nil,0,0,false)end) or all("BlueprintGeneratedClass")
        for _,cls in ipairs(list) do
            local n=short(cls):lower()
            if b.models[n] or n:match("^weap_") then b.classes[n]=cls;count=count+1 end
        end
        for _,w in ipairs(all("ShooterWeapon")) do
            if sameWorld(b,w) then b.classes[model(w)]=w:GetClass() end
        end
        if count==0 and not b.catalogued and ForEachUObject then
            b.catalogued=true
            pcall(function()
                ForEachUObject(function(o)
                    local n=o:GetFName():ToString():lower()
                    if (b.models[n] or n:match("^weap_.*_c$")) and kind(o,"/Script/CoreUObject.Class") then
                        b.classes[n]=o;count=count+1
                    end
                end)
            end)
        end
        once(b,"classCount","available vehicle/weapon classes="..count)
        if b.lastClassDumpCount~=count then
            b.lastClassDumpCount=count
            local known,paths={},{}
            for key,cls in pairs(b.classes) do
                if obj(cls) then
                    known[#known+1]=key
                    paths[#paths+1]=key.."\t"..id(cls)
                end
            end
            table.sort(paths)
            write("asset-paths.tsv",table.concat(paths,"\n").."\n")
            table.sort(known)
            write("loaded.txt",table.concat(known,"\n").."\n")
        end
    end
    local teamKeys={"Team","OwningTeam","m_OwningTeam","VehicleTeam","m_Team"}
    local function teamOf(a)
        local t=read(function()return a:GetTeam()end)
        if t==1 or t==2 then return t end
        for _,k in ipairs(teamKeys) do
            t=get(a,k)
            if t==1 or t==2 then return t end
        end
    end
    local function assign(a,team)
        local any=false
        for _,k in ipairs(teamKeys) do
            if set(a,k,team) then any=true end
        end
        return any or teamOf(a)==team
    end
    local function seat(b,s,c)
        if not sameWorld(b,s) then return end
        local key=id(s)
        if c then c.seats[key]=s end
        local original=b.seats[key]
        if not original then
            original={s=s}
            for _,k in ipairs({"EntryTime","ExitTime","SwitchTime","bRestrictedToOfficers","bRestrictedToRecon","bSupportAllRoles","bOnlyAllowArmourUnitsIn","bOnlyAllowSameUnitMembers","bAllowEntryDuringMatchWarmup"}) do
                local v=get(s,k)
                if type(v)=="number" or type(v)=="boolean" then original[k]=v end
            end
            b.seats[key]=original
        end
        local wantSig=(b.opt.FastSeat or 0)*4+(b.opt.FreeRoles or 0)
        if original.appliedSig==wantSig then return end
        for k,v in pairs(original) do
            if k~="appliedSig" and k~="savedRoles" then
                if type(v)=="number" then set(s,k,b.opt.FastSeat==1 and .15 or v)
                elseif type(v)=="boolean" then
                    local value=v
                    if b.opt.FreeRoles==1 then value=(k=="bSupportAllRoles" or k=="bAllowEntryDuringMatchWarmup") end
                    set(s,k,value)
                end
            end
        end
        pcall(function()
            local supported=s.SupportedRoles
            if type(supported.bSupportAllRoles)=="boolean" then
                if original.savedRoles==nil then original.savedRoles=supported.bSupportAllRoles end
                supported.bSupportAllRoles=b.opt.FreeRoles==1 or original.savedRoles
            end
        end)
        original.appliedSig=wantSig
    end
    local function pickTeamPS(b,team)
        for _,u in ipairs(b.slots) do
            if u.enabled and u.team==team and obj(u.ps) then return u.ps end
        end
        if team==b.side and obj(b.pc) then return b.pc.PlayerState end
    end
    local function disableInactivity(a)
        if not obj(a) then return end
        for _,prop in ipairs({"InactivityMonitor","VehicleInactivityMonitor"}) do
            local comp=get(a,prop)
            if obj(comp) then
                pcall(function() comp:SetComponentTickEnabled(false) end)
                pcall(function() comp:Deactivate() end)
                set(comp,"bAutoActivate",false)
            end
        end
    end
    local function isSpgModel(name)
        local s=tostring(name or ""):lower()
        return s:find("brummbar",1,true)~=nil
            or s:find("bishop",1,true)~=nil
            or s:find("panzeriii",1,true)~=nil
            or s:find("sherman_105",1,true)~=nil
            or s:find("kv-2",1,true)~=nil
            or s:find("kv2",1,true)~=nil
            or s:find("churchill_avre",1,true)~=nil
    end
    local function isSpgActor(a,name)
        if isSpgModel(name) then return true end
        return obj(a) and kind(a,"/Script/HLL.SelfPropelledArtillery")
    end
    local function registerCar(b,a,team)
        if not sameWorld(b,a) then return end
        local key=id(a)
        local c=b.vehicles[key]
        local name=model(a)
        local spec=b.models[name]
        if spec then
            b.classes[name]=a:GetClass()
            local spg=isSpgActor(a,name)
            if not c then
                local tm=team or teamOf(a) or spec.team
                c={actor=a,key=key,name=name,keyName=name,team=tm,tank=(spec.family=="tank" or spec.family=="scout"),isRecon=(spec.family=="scout"),isSpg=spg,seats={},pos=loc(a),killerPS=pickTeamPS(b,tm)}
                b.vehicles[key]=c
            else
                if team then c.team=team end
                if c.isSpg==nil then c.isSpg=spg end
            end
            if c.created or c.ai or c.emptyOnly then disableInactivity(a) end
        end
        for _,k in ipairs({"DriverSeat","LoaderSeat","GunnerSeat","CommanderSeat","FrontPassengerSeat"}) do
            local s=get(a,k)
            if obj(s) then seat(b,s,c) end
        end
        return c
    end
    local surveyClasses={"HLLSeat","VehicleSeat","Seat","TankMovementComponent","BaseVehicleMovementComponent",
        "WheeledVehicleMovementComponent4W","BaseTank","BaseVehicle","Howitzer","Artillery"}
    local function surveyClass(b,n,seen)
        for _,o in ipairs(all(n)) do
            if sameWorld(b,o) then
                local a=o
                if n:find("Seat") then
                    a=read(function()return o:GetSeatOwner()end)
                    seat(b,o,b.vehicles[id(a)])
                elseif n:find("Movement") then a=o:GetOwner() end
                if obj(a) and not seen[id(a)] then
                    seen[id(a)]=true;registerCar(b,a)
                end
            end
        end
    end
    local function survey(b,now)
        local seatOptSig=(b.opt.FastSeat or 0)*4+(b.opt.FreeRoles or 0)
        local optChanged=(b.lastSeatOptSig~=nil and b.lastSeatOptSig~=seatOptSig)
        b.lastSeatOptSig=seatOptSig
        if optChanged then
            for k,r in pairs(b.seats) do
                if not obj(r.s) or id(r.s)~=k then b.seats[k]=nil else seat(b,r.s) end
            end
        end
        if now<(b.surveyAt or 0) then return end
        if not optChanged then
            for k,r in pairs(b.seats) do
                if not obj(r.s) or id(r.s)~=k then b.seats[k]=nil else seat(b,r.s) end
            end
        end
        local seen={}
        if not b.surveyInit then
            b.surveyInit=true
            b.surveyAt=now+30.0
            for _,n in ipairs(surveyClasses) do surveyClass(b,n,seen) end
            return
        end
        if b.surveyRequested then
            b.surveyRequested=nil
            b.surveyAt=now+30.0
            for _,n in ipairs({"HLLSeat","BaseTank","BaseVehicle"}) do surveyClass(b,n,seen) end
            return
        end
        -- Gentle 30s fallback stagger (1 class per 30s instead of periodic 4s FindAllOf polling)
        b.surveyAt=now+30.0
        b.surveyIdx=((b.surveyIdx or 0)%#surveyClasses)+1
        surveyClass(b,surveyClasses[b.surveyIdx],seen)
    end
    local function isAnyHumanPawn(b,p)
        if not obj(p) then return false end
        if obj(b.hero) and same(p,b.hero) then return true end
        local pk=b.humanPawns and id(p) or nil
        if pk~=nil and b.humanPawns[pk]==true then return true end
        -- When a human sits in a vehicle seat, PlayerState.PawnPrivate becomes the seat pawn rather than the character,
        -- so check directly for non-bot ShooterCharacter / human PlayerController / non-bot PlayerState!
        if kind(p,"/Script/HLL.ShooterBot") then return false end
        if kind(p,"/Script/HLL.ShooterCharacter") then return true end
        local pps=read(function() return p.PlayerState end)
        if obj(pps) then
            if read(function() return pps.bIsABot==true end,false) then return false end
            local psk=id(pps)
            if psk and b.humanKeys and b.humanKeys[psk] then return true end
        end
        local ctrl=read(function() return p:GetController() end)
        if obj(ctrl) and kind(ctrl,"/Script/Engine.PlayerController") then return true end
        return false
    end
    local function isSeatOccupiedByHuman(b,seat)
        if not obj(seat) then return false end
        local sk=id(seat)
        if sk and b.humanPawns and b.humanPawns[sk]==true then return true end
        local hp=b.pc and b.pc:K2_GetPawn() or nil
        if obj(hp) and same(seat,hp) then return true end
        local ctrl=read(function() return seat:GetController() end)
        if obj(ctrl) and kind(ctrl,"/Script/Engine.PlayerController") then return true end
        local sps=read(function() return seat.PlayerState end)
        if obj(sps) and read(function() return sps.bIsABot~=true end,false) then return true end
        return isAnyHumanPawn(b,get(seat,"CurrentOccupant"))
    end
    local function humanInTank(b,c)
        local a=c.actor
        if not obj(a) then return false end
        local p=b.pc and b.pc:K2_GetPawn() or nil
        if obj(p) then
            if same(a,p) then return true end
            if read(function()return same(p:GetCurrentSeat():GetSeatOwner(),a)end,false) then return true end
        end
        for _,sn in ipairs({"DriverSeat","GunnerSeat","CommanderSeat"}) do
            local s=get(a,sn)
            if obj(s) and isSeatOccupiedByHuman(b,s) then return true end
        end
        for _,s in pairs(c.seats or {}) do
            if obj(s) and isSeatOccupiedByHuman(b,s) then return true end
        end
        return false
    end
    local function occupied(b,c)
        return humanInTank(b,c)
    end
    local function loadBlueprintClass(b,key)
        key=key:lower()
        if obj(b.classes[key]) then return b.classes[key] end
        local loaded=read(function()return FindObject("BlueprintGeneratedClass",key,0,0)end)
        if obj(loaded) and short(loaded):lower()==key then b.classes[key]=loaded;return loaded end
        local paths=ensureAssetPaths(b)
        local pkg=paths[key]
        if not pkg then
            local stem,numSuffix=key:match("^(.*)(_%d+)_c$")
            if stem and paths[stem.."_c"] then pkg=paths[stem.."_c"]..numSuffix end
        end
        if pkg then
            local cls=read(function()return ref(b,pkg,true)end)
            if obj(cls) then b.classes[key]=cls;return cls end
        end
    end
    local function classFor(b,names,excludeToken)
        ensureAssetPaths(b)
        for _,n in ipairs(names) do
            local low=n:lower()
            for _,cand in ipairs({"weap_"..low.."_c","weap_"..low.."_v2_c",low.."_c"}) do
                if not (excludeToken and cand:find(excludeToken,1,true)) then
                    local cls=loadBlueprintClass(b,cand)
                    if obj(cls) then return cls end
                end
            end
            for key,cls in pairs(b.classes) do
                if key:match("^weap_") and key:find(low,1,true) and not (excludeToken and key:find(excludeToken,1,true)) and obj(cls) then
                    return cls
                end
            end
            for key,pkg in pairs(b.paths or {}) do
                if key:match("^weap_") and key:find(low,1,true) and not (excludeToken and key:find(excludeToken,1,true)) then
                    local cls=read(function()return ref(b,pkg,true)end)
                    if obj(cls) then b.classes[key]=cls;return cls end
                end
            end
            for _,sub in ipairs({"/Game/Blueprints/Weapons/WeapBP_V2/Weap_"..n,"/Game/Blueprints/Weapons/WeapBP_V2/Weap_"..n.."_V2"}) do
                local cls=read(function()return ref(b,sub,true)end)
                if obj(cls) then return cls end
            end
        end
    end
    local function findItem(p,names,excludeToken)
        local inv=get(p,"Inventory")
        if not inv then return end
        for i=1,nitems(inv,32) do
            local w=inv[i]
            if obj(w) then
                local key=model(w)
                if not (excludeToken and key:find(excludeToken,1,true)) then
                    for _,token in ipairs(names) do
                        if key:find(token:lower(),1,true) then return i-1,w end
                    end
                end
            end
        end
    end
    local function supply(b,p,names,slotName,excludeToken)
        local existingSlot,existingW=findItem(p,names,excludeToken)
        if existingSlot then return true,existingW,existingSlot end
        local cls=classFor(b,names,excludeToken)
        if not obj(cls) then return false end
        local inv=p.Inventory
        local count=nitems(inv,32)
        local ix=slotName and INV_SLOTS[slotName] or nil
        if not ix or (ix<count and obj(inv[ix+1])) then
            ix=nil
            for j=1,8 do
                local u=INV_SLOTS["WS_Utility"..j]
                if u and (u>=count or not obj(inv[u+1])) then ix=u;break end
            end
            if not ix and slotName=="WS_Grenade" then ix=INV_SLOTS.WS_Grenade end
        end
        if not ix then return false end
        local pose=trans(loc(p),0)
        local w=create(b.game,b.gm,cls,pose,p)
        if not w then return false end
        local ok=pcall(function()
            assert(kind(w,"/Script/HLL.ShooterWeapon"))
            finish(b.game,w,pose)
            if not same(w.MyPawn,p) then w.MyPawn=p;w:OnRep_MyPawn() end
            assert(same(w.MyPawn,p))
            for pad=count+1,ix do inv[pad]=nil end
            inv[ix+1]=w
            assert(same(inv[ix+1],w))
            pcall(function()
                if (w.CurrentAmmoInfo.CurrentAmmo or 0)<2 then w.CurrentAmmoInfo.CurrentAmmo=4 end
                if (w.CurrentClipInfo.CurrentAmmoInWeapon or 0)<1 then w.CurrentClipInfo.CurrentAmmoInWeapon=1 end
                w.CurrentClipInfo.bChambered=true
            end)
        end)
        if not ok then pcall(function()w:K2_DestroyActor()end);return false end
        return true,w,ix
    end
    local function faction(b,t)
        return effectiveFactionInfo(b,t,b.map).code
    end
    local function ensureCommanderPlatoon(b,ps)
        local pl=ps:GetPlatoon()
        if obj(pl) and pl.Team==b.side then return pl end
        if obj(b.cmdPlatoon) and b.cmdPlatoon.Team==b.side then
            pcall(function()
                ps:SetPlatoon(b.cmdPlatoon)
                b.cmdPlatoon.Officer=ps
                register(b.cmdPlatoon.Members,ps)
                b.cmdPlatoon:OnRep_Officer()
                b.cmdPlatoon:OnRep_Members()
            end)
            if obj(ps:GetPlatoon()) then return b.cmdPlatoon end
        end
        local cls=obj(b.clsPlatoon) and b.clsPlatoon or findClass("/Script/HLL.HLLPlatoon")
        if obj(cls) then b.clsPlatoon=cls else return nil end
        local pose=trans(b.here or v3(0,0,0),0)
        local unit=create(b.game,b.gm,cls,pose,nil)
        if not obj(unit) then return nil end
        local ok=pcall(function()
            unit.Team=b.side
            unit.Type=enum("EPlatoonType","ArmyCommander",3)
            finish(b.game,unit,pose)
            local list=b.side==1 and b.state.AxisPlatoons or b.state.AlliesPlatoons
            local rowIdx=register(list,unit)
            unit.Officer=ps
            ps:SetPlatoon(unit)
            register(unit.Members,ps)
            if rowIdx then ps.RepPlayerInfo.PlatoonIndex=rowIdx-1 end
            pcall(function() unit:OnRep_Officer() end)
            unit:OnRep_Members()
        end)
        if ok and obj(ps:GetPlatoon()) then
            b.cmdPlatoon=unit
            note("Commander personal OP platoon active "..short(unit))
            return unit
        end
        pcall(function() unit:K2_DestroyActor() end)
        return nil
    end
    local function post(b,now,at)
        local ps=b.pc.PlayerState
        local p=b.hero
        if not p or not b.here then return false end
        local platoon=ps:GetPlatoon()
        if not obj(platoon) then platoon=ensureCommanderPlatoon(b,ps) end
        at=at or step(b.here,math.cos(math.rad(p:K2_GetActorRotation().Yaw))*155,
                           math.sin(math.rad(p:K2_GetActorRotation().Yaw))*155,-90)
        local s={manual=true,team=b.side,unit=0,pawn=p,ps=ps,targetAt=step(at,200,0),flag="manual",tag="PLAYER"}
        b.posts=b.posts or {};b.cooldowns=b.cooldowns or {}
        local old=b.posts.personal
        Posts.build(b,s,at,obj(platoon),"personal",now)
        local r=b.posts.personal
        if r and r~=old then
            r.manual=true;b.personal=r
            set(r.actor,"bCanBeDamaged",false);set(r.actor,"bCanBeRemovedByCommander",false)
            set(r.actor,"DamageFilterType",4)
            return true
        end
        return false
    end
    local function commander(b,now)
        if b.opt.Commander~=1 or not b.hero then return end
        if isZombieTeam(b,who(b.pc and b.pc.PlayerState)) then return end
        b.commandRole=b.commandRole or roleValue("ArmyCommander")
        local ps=b.pc.PlayerState
        if not b.commandRole or ps:GetPlayerRole()~=b.commandRole then return end
        -- Watch LMB Outpost placement helper when Commander holds the Officer OP Watch:
        local cw=get(b.hero,"CurrentWeapon")
        if obj(cw) then
            local wn=model(cw)
            if wn:find("watch",1,true) and not wn:find("commander",1,true) then
                local firing=read(function()return b.hero:IsFiring()end,false)
                if firing and now>=(b.watchOpCooldown or 0) then
                    b.watchOpCooldown=now+1.6
                    local yaw=math.rad(b.hero:K2_GetActorRotation().Yaw)
                    local spot=step(b.here,math.cos(yaw)*185,math.sin(yaw)*185,-90)
                    if post(b,now,spot) then note("Commander OP placed via PocketWatch") end
                end
            end
        end
        if now<(b.kitAt or 0) or b.given==id(b.hero) then return end
        b.kitAt=now+2
        scanClasses(b,now)
        ensureCommanderPlatoon(b,ps)
        local f=faction(b,b.side)
        local watchList=({
            GER={"Watch_GER_V2","Watch_GER"},
            US={"Watch_US_V2","Watch_US"},
            RU={"Watch_RU_V2","Watch_SOV_V2","Watch_RUS_V2","Watch_US_V2"},
            COM={"Watch_CW_V2","Watch_GB_V2","Watch_UK_V2","Watch_CAN_V2","Watch_US_V2"}
        })[f]
        local n=0
        if supply(b,b.hero,watchList,nil,"commander") then n=n+1 end
        if b.givenCount~=n then note("commander OP watch available="..n.."/1");b.givenCount=n end
        if n==1 then b.given=id(b.hero) else b.kitAt=now+6 end
    end
    local function keep(b,now)
        if b.opt.KeepOP~=1 or now<(b.keepAt or 0) then return end
        b.keepAt=now+0.85
        local ps=b.pc.PlayerState
        local platoon=ps:GetPlatoon()
        local spawns=b.state.RegisteredSpawns
        for i=1,nitems(spawns,512) do
            local a=spawns[i]
            if kind(a,"/Script/HLL.Outpost") and a.m_OwningTeam==b.side then
                local owner=read(function()return a:GetOwner()end)
                local own=same(owner,b.hero) or same(owner,ps) or same(owner,b.pc)
                if not own and obj(platoon) and same(a.m_OwningPlatoon,platoon) then
                    own=true
                    for _,r in pairs(b.posts or {}) do
                        if same(r.actor,a) and not r.manual then own=false;break end
                    end
                end
                if own and (not b.personal or b.personal.key~=id(a)) then
                    b.personal={actor=a,key=id(a),at=loc(a),team=b.side,op=true,group=id(platoon)}
                    note("Player permanent OP tracked at "..tostring(b.personal.at and math.floor(b.personal.at.X)))
                end
            end
        end
        local r=b.personal
        if not r then return end
        if obj(r.actor) and r.key==id(r.actor) then
            set(r.actor,"bCanBeDamaged",false);set(r.actor,"bCanBeRemovedByCommander",false)
            set(r.actor,"DamageFilterType",4)
            if obj(platoon) and not same(r.actor.m_OwningPlatoon,platoon) then
                pcall(function() r.actor.m_OwningPlatoon=platoon;r.group=id(platoon) end)
            end
            pcall(function()r.actor:SetLifeSpan(0)end)
        elseif r.at and b.side==r.team then
            -- Immediately restore player's OP if enemy proximity or sector flip removed it!
            b.keepAt=now+1.5
            local p=b.hero or b.pc
            if obj(p) then
                if not obj(platoon) and ps:GetPlayerRole()==(b.commandRole or roleValue("ArmyCommander")) then
                    platoon=ensureCommanderPlatoon(b,ps)
                end
                if obj(b.hero) then post(b,now,r.at) end
            end
        end
    end

    -- Plan A: Dual AI Tank Crew (Independent Pool, Excluded from 25v25 Infantry)
    -- Native PhysX track driving, 3D TurretController2 rotation & AP/HE cannon fire run at 60Hz in C++ (HLLTank::Tick).
    local function aim(p,a,d,h) return step(p,math.cos(a)*d,math.sin(a)*d,h) end
    local function wrap(a) return math.atan(math.sin(a),math.cos(a)) end
    local function clamp(x,lo,hi) return math.min(hi,math.max(lo,x)) end
    local function hasRotatingTurret(name)
        local s=tostring(name or ""):lower()
        return not (s:find("brummbar",1,true) or s:find("stug",1,true) or s:find("su_76",1,true) or s:find("bishop",1,true))
    end
    local function field(b,t)
        local td=b.director and b.director.teams[t]
        local row=td and (td.atk or td.def) or b.rows and b.rows[1]
        return row and row.at
    end
    local function nearest(b,t)
        local goal=field(b,t)
        if not goal then return end
        local best,d
        for _,h in ipairs(b.bays) do
            local q=dist(h.at,goal)
            if h.team==t and (not d or q<d) then best=h;d=q end
        end
        if not best then
            for _,h in ipairs(getBases(b.state,b.map)[t]) do
                local q=dist(h.at,goal)
                if not d or q<d then best=h;d=q end
            end
        end
        if best then return best.at,bearing(best.at,goal) end
    end
    local function atPlayer(b,mode)
        if not b.here then return end
        local camera=b.pc.PlayerCameraManager
        local r=camera:GetCameraRotation()
        local a=math.rad(r.Yaw)
        if mode=="aim" then
            local p=vec(camera:GetCameraLocation())
            local pitch=math.rad(r.Pitch)
            local hit,at=trace(b,b.hero,p,aim(p,a,100000*math.cos(pitch),100000*math.sin(pitch)))
            if hit and at and dist(at,b.here)>520 then return at,a end
        end
        return aim(b.here,a,1250),a
    end
    local function isVehicleOrWreckActor(b,hitActor,hitComp)
        if obj(hitActor) then
            if kind(hitActor,"/Script/HLL.HLLVehicle")
                or kind(hitActor,"/Script/HLL.BaseTank")
                or kind(hitActor,"/Script/HLL.BaseVehicle")
                or kind(hitActor,"/Script/HLL.HLLVehicleWreck") then
                return true
            end
            local clsName=model(hitActor)
            if b.models and b.models[clsName] then return true end
        end
        local nm=((obj(hitActor) and short(hitActor) or "").."/"..(obj(hitActor) and model(hitActor) or "").."/"..(obj(hitComp) and short(hitComp) or "")):lower()
        if nm=="/" or nm=="//" then return false end
        for _,tok in ipairs({"tank","wreck","vehicle","sherman","panzer","tiger","panther","t34","t-34","t70","churchill","cromwell","crusader","firefly","stuart","luchs","puma","greyhound","tetrarch","brummbar","bishop","daimler","halftrack","bp_is_","sm_is1","kv-2","kv2","bp_kv"}) do
            if nm:find(tok,1,true) then return true end
        end
        if nm:find("[^%a]is_") or nm:find("^is_") or nm:find("[^%a]kv[-_]?%d") or nm:find("^kv[-_]?%d") then
            return true
        end
        return false
    end
    local function getPlayableMapBounds(b)
        local _,raw=computePlayableMapBounds(b)
        return raw
    end
    local function isInsidePlayableMap(b,pos,marginCm)
        if not pos then return false end
        local m=marginCm or 0
        if m<0 then return true end
        local bb=getPlayableMapBounds(b)
        if not bb then return true end
        local maxSafeM=math.min(m,math.max(0,(bb.maxX-bb.minX)*0.25),math.max(0,(bb.maxY-bb.minY)*0.25))
        return pos.X>=bb.minX+maxSafeM and pos.X<=bb.maxX-maxSafeM
           and pos.Y>=bb.minY+maxSafeM and pos.Y<=bb.maxY-maxSafeM
    end
    local function clampPointToPlayableMap(b,pos,marginCm)
        if not pos then return pos end
        local bb=getPlayableMapBounds(b)
        if not bb then return pos end
        local m=math.min(marginCm or 4500,math.max(0,(bb.maxX-bb.minX)*0.25),math.max(0,(bb.maxY-bb.minY)*0.25))
        return v3(clamp(pos.X,bb.minX+m,bb.maxX-m),clamp(pos.Y,bb.minY+m,bb.maxY-m),pos.Z)
    end
    local function footprint(b,p,a,relaxed,boundsMarginCm)
        local bMargin=(boundsMarginCm==nil) and 4500 or boundsMarginCm
        if bMargin>0 and not isInsidePlayableMap(b,p,bMargin) then return end
        -- Wide vertical search (up=4500, down=6500) catches steep elevation shifts across Kursk / Hill 400 / El Alamein!
        local floor,hitActor,hitComp=ground(b,b.gm,p,4500,6500)
        if not floor then return end
        if isVehicleOrWreckActor(b,hitActor,hitComp) then return end
        local gndPos=step(floor,0,0,-99)
        if bMargin>0 and not isInsidePlayableMap(b,gndPos,bMargin) then return end
        if isPointUnderwater(b,b.gm,gndPos) then return end
        if not isLandscapeSurface(hitActor,hitComp) then
            local badSurf=isBadOrRoofSurface(b,b.gm,gndPos,hitActor,hitComp,true)
            if badSurf then return end
        end
        -- 4-corner flatness & water/roof validation (+-220cm fwd/back x +-145cm left/right)
        local fx,fy=math.cos(a),math.sin(a)
        local rx,ry=-fy,fx
        local minZ,maxZ=gndPos.Z,gndPos.Z
        local maxDZ=relaxed and 95 or 72
        local minNZ=relaxed and 0.80 or 0.85
        for _,cOff in ipairs({{220,145},{220,-145},{-220,145},{-220,-145}}) do
            local cx=gndPos.X+fx*cOff[1]+rx*cOff[2]
            local cy=gndPos.Y+fy*cOff[1]+ry*cOff[2]
            local ch,cat,cnz=trace(b,b.gm,v3(cx,cy,gndPos.Z+260),v3(cx,cy,gndPos.Z-320))
            if not ch or not cat or (cnz and cnz>0 and cnz<minNZ) then return end
            if cat.Z<minZ then minZ=cat.Z end
            if cat.Z>maxZ then maxZ=cat.Z end
        end
        if (maxZ-minZ)>maxDZ then return end
        -- Fixed BoxTrace height: floor is ALREADY at.Z+99cm! Offset +22cm -> at.Z+121cm with halfZ 82..92cm
        -- spans at.Z+29..213cm (eliminates the old 1.24m vertical blind gap that missed low walls, hedges & rocks!)
        local center=v3(gndPos.X,gndPos.Y,maxZ+121)
        local ext=relaxed and v3(300,160,82) or v3(360,185,92)
        if b.sys:BoxTraceSingle(b.gm,center,step(center,0,0,4),ext,
            {Pitch=0,Yaw=math.deg(a),Roll=0},0,false,{},0,{},true,clearColor,clearColor,0) then return end
        -- 14m forward exit runway check so tanks NEVER spawn nose-first into a wall/hedge/barn/trench!
        for _,runDist in ipairs({650,1250}) do
            local rHit,rAt,rNz=trace(b,b.gm,v3(gndPos.X+fx*220,gndPos.Y+fy*220,maxZ+95),
                v3(gndPos.X+fx*runDist,gndPos.Y+fy*runDist,maxZ+95),false,0)
            if rHit and rAt and (not rNz or rNz<0.70) then return end
            local gHit,gAt,gNz=trace(b,b.gm,v3(gndPos.X+fx*runDist,gndPos.Y+fy*runDist,maxZ+240),
                v3(gndPos.X+fx*runDist,gndPos.Y+fy*runDist,maxZ-280),false,0)
            if not gHit or not gAt or (gNz and gNz>0 and gNz<0.70) or (maxZ-gAt.Z)>135 then return end
        end
        local minVehDist=relaxed and 1400 or 1800
        for _,c in pairs(b.vehicles) do
            if c then
                local vp=(obj(c.actor) and loc(c.actor)) or c.pos
                if vp and dist(vp,p)<minVehDist then return end
            end
        end
        for _,w in pairs(b.deadWrecks or {}) do
            local wp=(obj(w.actor) and loc(w.actor)) or w.pos
            if wp and dist(wp,p)<minVehDist then return end
        end
        for _,w in pairs(b.dynamicWrecks or {}) do
            local wp=(obj(w.actor) and loc(w.actor)) or w.pos
            if wp and dist(wp,p)<minVehDist then return end
        end
        if b.here and dist(b.here,p)<520 then return end
        return v3(gndPos.X,gndPos.Y,maxZ+143)
    end
    local function catalog(b,name)
        return loadBlueprintClass(b,name)
    end
    local function retireCrewPawn(m)
        if not m then return end
        if obj(m.ai) then pcall(function() if obj(m.ai:K2_GetPawn()) then m.ai:UnPossess() end end) end
        if obj(m.pawn) and kind(m.pawn,"/Script/HLL.ShooterBot") then
            pcall(function() m.pawn:SetActorHiddenInGame(true); m.pawn:SetActorEnableCollision(false) end)
            pcall(function() m.pawn:K2_DestroyActor() end)
        end
        m.pawn=nil
    end
    local function retireTankCrew(b,c,full)
        if not c or not c.crew then return end
        for k,m in pairs(c.crew) do
            retireCrewPawn(m)
            if full then
                if obj(m.ps) then
                    local psKey=id(m.ps)
                    pcall(function() m.ps:K2_DestroyActor() end)
                    if obj(b.state) and read(function() return index(b.state.PlayerArray,m.ps)~=nil end,false) then
                        pcall(removeFromArray,b.state.PlayerArray,m.ps)
                    end
                    if b.roster and psKey and (not obj(m.ps) or not read(function() return obj(b.state) and index(b.state.PlayerArray,m.ps) end,false)) then b.roster[psKey]=nil end
                    if b.scores and psKey then b.scores[psKey]=nil end
                end
                if obj(m.ai) then
                    pushAIPool(b,m.team or c.team,m.ai)
                end
                c.crew[k]=nil
            end
        end
        if full then c.crew=nil end
    end
    local function seatCrewMember(b,c,slotKey,seatObj,now)
        if not obj(seatObj) or not obj(c.actor) or not c.pos then return false end
        seat(b,seatObj,c)
        local occ=get(seatObj,"CurrentOccupant")
        if obj(occ) then
            -- Never displace any human player!
            if isAnyHumanPawn(b,occ) then return false end
            if c.crew and c.crew[slotKey] and obj(c.crew[slotKey].pawn) and same(occ,c.crew[slotKey].pawn) then
                return true
            end
            return false
        end
        c.crew=c.crew or {}
        local m=c.crew[slotKey]
        local roleName=(slotKey=="driver") and "Crewman" or "TankCommander"
        local roleId=roleValue(roleName) or ((slotKey=="driver") and 11 or 12)
        local pose=trans(step(c.pos,0,0,260),0)
        if not m or not obj(m.ai) or not obj(m.ps) then
            b.crewSeq=(b.crewSeq or 0)+1
            local seq=b.crewSeq
            local tag=(c.team==1 and "[TANK-AX] " or "[TANK-AL] ")..(slotKey=="driver" and "DRV-" or "GUN-")..seq
            local ai=popAIPool(b,c.team)
            local reused=(ai~=nil)
            if not reused then
                local aiCls=obj(b.clsAI) and b.clsAI or findClass("/Script/HLL.ShooterAIController")
                if obj(aiCls) then b.clsAI=aiCls end
                ai=create(b.game,b.gm,aiCls,pose,nil,1)
            end
            if not obj(ai) then return false end
            local okCtrl=pcall(function()
                if not reused then
                    ai.bWantsPlayerState=true
                    finish(b.game,ai,pose)
                end
                local ps=ai.PlayerState
                if not liveObj(b,ps) then
                    pcall(function() ai.PlayerState=nil end)
                    ps=create(b.game,b.gm,b.gm.PlayerStateClass,pose,ai,1)
                    assert(obj(ps),"crew PS")
                    ps.bIsABot=true;ps.bOnlySpectator=false;ps.bIsSpectator=false;ps.bIsInactive=false
                    ps.PlayerNamePrivate=tag;ps.PlayerId=70000+seq
                    ps.RepPlayerInfo.PlayerTeam=c.team;ps.RepPlayerInfo.PlayerRole=roleId;ps.RepPlayerInfo.LoadoutID=0
                    finish(b.game,ps,pose)
                    ai.PlayerState=ps
                else
                    ps.bIsABot=true;ps.bOnlySpectator=false;ps.bIsSpectator=false;ps.bIsInactive=false
                    ps.PlayerNamePrivate=tag;ps.PlayerId=70000+seq
                    ps.RepPlayerInfo.PlayerTeam=c.team;ps.RepPlayerInfo.PlayerRole=roleId;ps.RepPlayerInfo.LoadoutID=0
                end
                ps.PlayingState=2
                b.roster[id(ps)]={tag=tag,team=c.team,ps=ps,ai=ai,isTankCrew=true}
                register(b.state.PlayerArray,ps)
                register(b.gm.BotControllers,ai)
                m={ai=ai,ps=ps,team=c.team,roleId=roleId,roleName=roleName,tag=tag,num=70000+seq}
            end)
            if not okCtrl or not m then
                if obj(ai) then destroyAIController(ai) end
                return false
            end
            c.crew[slotKey]=m
        end
        retireCrewPawn(m)
        local botCls=obj(b.clsBot) and b.clsBot or findClass("/Script/HLL.ShooterBot")
        if obj(botCls) then b.clsBot=botCls end
        local p=create(b.game,b.gm,botCls,pose,nil,1)
        if not obj(p) then return false end
        local okSeat,err=pcall(function()
            p.AutoPossessAI=0;p.AutoPossessPlayer=0;p.AutoReceiveInput=0;p.m_BackupTeam=c.team
            pcall(function() p:SetActorHiddenInGame(true) end)
            -- Lightweight tanker visual fit (never added to b.slots or st.Bots; overhead indicators disabled!)
            local crewProxy={pawn=p,team=c.team,roleName=roleName,roleId=roleId,num=m.num,tag=m.tag,isTankCrew=true}
            pcall(setupModel,b,crewProxy,b.gm,b.map)
            finish(b.game,p,pose)
            pcall(function() p:SetActorHiddenInGame(true) end)
            m.ai:Possess(p)
            m.ps.PlayingState=2
            m.ps.LastPawnRestartTime=now
            if crewProxy.outfit then pcall(Looks.apply,p,crewProxy.outfit,b,false,true,false) end
            if ModHost and ModHost.active then pcall(ModHost.stylePawn,b.state,p,c.team,false) end
            m.pawn=p
            m.bornAt=now
            m.hiddenUntilSeated=true
            pcall(function() p:Server_TryEnterSeatActor(seatObj) end)
            -- Only reveal once actually seated inside the tank (prevents visible pop-in above tank roof!)
            if same(get(seatObj,"CurrentOccupant"),p) then
                m.hiddenUntilSeated=nil
                pcall(function() p:SetActorHiddenInGame(false) end)
            end
        end)
        if not okSeat then
            once(b,"crewSeatErr"..slotKey,"tank crew seat err: "..tostring(err):sub(-140))
            retireCrewPawn(m)
            return false
        end
        if slotKey=="gunner" then c.killerPS=m.ps end
        note(("tank crew queued %s [%s] -> %s team=%d seated=%s"):format(
            m.tag,slotKey,c.name,c.team,tostring(same(get(seatObj,"CurrentOccupant"),p))))
        return true
    end
    local function maintainTankCrew(b,c,now)
        if not obj(c.actor) or not c.pos then return end
        -- Strictly AI-crewed tanks ONLY (c.ai and crewMode 1 or 2).
        -- Empty HQ tanks and player-spawned empty tanks (crewMode==0 / c.emptyOnly) NEVER get AI crew!
        if not c.ai or (c.crewMode~=1 and c.crewMode~=2) then return end
        local autoCrew=(not b.opt or b.opt.TankAutoCrew~=0)
        local drvSeat=get(c.actor,"DriverSeat")
        local gunSeat=get(c.actor,"GunnerSeat")
        local cmdSeat=get(c.actor,"CommanderSeat")
        local hDrv=isSeatOccupiedByHuman(b,drvSeat)
        local hGun=isSeatOccupiedByHuman(b,gunSeat)
        local hCmd=isSeatOccupiedByHuman(b,cmdSeat)
        local seatMask=(hDrv and 1 or 0)+(hGun and 2 or 0)+(hCmd and 4 or 0)
        local humanNow=(seatMask>0) or humanInTank(b,c)

        -- Instant reaction on human boarding or seat switching (bypass 0.30s throttle!)
        local seatChanged=(seatMask~=(c.lastHumanSeatMask or 0))
        c.lastHumanSeatMask=seatMask
        if not seatChanged and now<(c.crewCheckAt or 0) then return end
        c.crewCheckAt=now+(humanNow and 0.12 or 0.30)

        if obj(drvSeat) then seat(b,drvSeat,c) end
        if obj(gunSeat) then seat(b,gunSeat,c) end
        if obj(cmdSeat) then seat(b,cmdSeat,c) end

        if humanNow then
            c.humanWasIn=true
            c.humanExitAt=nil
        elseif c.humanWasIn then
            c.humanWasIn=false
            c.humanExitAt=now
        end

        -- Clean up any evicted AI crew pawn immediately & reveal newly seated bots cleanly
        if c.crew then
            for slotKey,m in pairs(c.crew) do
                local targetSeat=(slotKey=="driver") and drvSeat or gunSeat
                if obj(m.pawn) then
                    local occ=obj(targetSeat) and get(targetSeat,"CurrentOccupant") or nil
                    local aliveCrew=read(function()return m.pawn:GetHealthState()==2 end,false)
                    local humanTookSeat=isSeatOccupiedByHuman(b,targetSeat)
                    local isSeated=obj(occ) and same(occ,m.pawn)
                    if isSeated and m.hiddenUntilSeated then
                        m.hiddenUntilSeated=nil
                        pcall(function() m.pawn:SetActorHiddenInGame(false) end)
                    end
                    local grace=(now<(m.bornAt or 0)+2.0) and not humanTookSeat
                    if not aliveCrew or (not isSeated and not grace) then
                        retireCrewPawn(m)
                    end
                end
            end
        end
        -- Short grace period right after human exits an AI tank so we don't fight quick re-entry
        if c.humanExitAt and now<c.humanExitAt+1.8 then return end

        -- Auto-fill matrix (2-crew AI tanks ONLY):
        --   * When SoloTankMode ~= 0 and human is inside -> pause AI crew completely so player drives & fires solo!
        --   * Human in Driver (F1)    -> AI fills Gunner (F2)
        --   * Human in Gunner (F2)    -> AI fills Driver (F1)
        --   * Human in Commander (F3) -> AI fills BOTH Driver (F1) & Gunner (F2) (original AI logic)
        local soloTakeover=(b.opt and (b.opt.SoloTankMode or 0)~=0) and humanNow
        if soloTakeover then
            if c.crew then
                for _,m in pairs(c.crew) do
                    if obj(m.pawn) then retireCrewPawn(m) end
                end
            end
            return
        end
        local allowCoop=(not humanNow) or autoCrew or hCmd
        local wantDriver=(c.crewMode==1) and allowCoop
        local wantGunner=(c.crewMode==1 or c.crewMode==2) and allowCoop
        if wantDriver and not hDrv and obj(drvSeat) then
            local m=c.crew and c.crew.driver
            local pending=m and obj(m.pawn) and now<(m.bornAt or 0)+2.0
            local occ=get(drvSeat,"CurrentOccupant")
            if not obj(occ) and not pending then seatCrewMember(b,c,"driver",drvSeat,now)
            elseif obj(occ) and not isAnyHumanPawn(b,occ) and obj(c.mesh) then
                local spd=obj(c.motor) and math.abs(read(function()return c.motor:GetForwardSpeed()end,0)) or 0
                if spd<45 then pcall(function() c.mesh:WakeAllRigidBodies() end) end
            end
        end
        if wantGunner and not hGun and obj(gunSeat) then
            local m=c.crew and c.crew.gunner
            local pending=m and obj(m.pawn) and now<(m.bornAt or 0)+2.0
            local occ=get(gunSeat,"CurrentOccupant")
            if not obj(occ) and not pending then seatCrewMember(b,c,"gunner",gunSeat,now) end
        end
    end
    local function tickSoloTankAutoCommanderSeat(b,now)
        if not b or not b.opt or (b.opt.SoloTankMode or 0)==0 then
            b.soloLastVeh=nil; b.soloSeatTries=0
            return
        end
        if now<(b.soloSeatPollAt or 0) then return end
        b.soloSeatPollAt=now+0.25
        local foundVeh,cmdSeat,curSeat,humanChar=nil,nil,nil,nil
        for _,c in pairs(b.vehicles or {}) do
            if obj(c.actor) then
                local cs=get(c.actor,"CommanderSeat")
                if obj(cs) then
                    local co=get(cs,"CurrentOccupant")
                    if obj(co) and isAnyHumanPawn(b,co) then
                        foundVeh=c.actor; cmdSeat=cs; curSeat=cs; humanChar=co
                        break
                    end
                    for _,sk in ipairs({"DriverSeat","GunnerSeat","LoaderSeat","FrontPassengerSeat"}) do
                        local s=get(c.actor,sk)
                        local o=obj(s) and get(s,"CurrentOccupant") or nil
                        if obj(o) and isAnyHumanPawn(b,o) then
                            foundVeh=c.actor; cmdSeat=cs; curSeat=s; humanChar=o
                            break
                        end
                    end
                    if foundVeh then break end
                end
            end
        end
        if not obj(foundVeh) or not obj(cmdSeat) or not obj(humanChar) then
            b.soloLastVeh=nil; b.soloSeatTries=0
            return
        end
        if same(curSeat,cmdSeat) then
            b.soloLastVeh=foundVeh
            b.soloSeatTries=99
            return
        end
        -- Only auto-switch freshly boarded player from DriverSeat -> CommanderSeat;
        -- NEVER yank the player out of GunnerSeat (F2) or after they have already entered CommanderSeat!
        local drvSeat=get(foundVeh,"DriverSeat")
        if not obj(drvSeat) or not same(curSeat,drvSeat) then
            b.soloLastVeh=foundVeh
            b.soloSeatTries=99
            return
        end
        if not same(foundVeh,b.soloLastVeh) then
            b.soloLastVeh=foundVeh
            b.soloSeatTries=0
        end
        if (b.soloSeatTries or 0)<5 then
            b.soloSeatTries=(b.soloSeatTries or 0)+1
            pcall(function()
                local occ=get(cmdSeat,"CurrentOccupant")
                if obj(occ) and not same(occ,humanChar) and not isAnyHumanPawn(b,occ) then
                    pcall(function() cmdSeat:ClearSeatOccupant() end)
                end
                if type(cmdSeat.EntryTime)=="number" then cmdSeat.EntryTime=0.15 end
                if type(cmdSeat.SwitchTime)=="number" then cmdSeat.SwitchTime=0.15 end
                -- AHLLSeat::Server_TrySwitchSeat(int32 NewSeatIndex) is the exact native F1/F2/F3 seat-switch RPC!
                local cmdIdx=tonumber(read(function() return cmdSeat:GetSeatIndex() end))
                    or tonumber(get(cmdSeat,"SeatIndex")) or 2
                local okSw=pcall(function() curSeat:Server_TrySwitchSeat(cmdIdx) end)
                if not okSw then
                    pcall(function() humanChar:Server_TrySwitchSeat(cmdIdx) end)
                end
            end)
            if b.soloSeatTries==1 then
                botFixLog(("[SOLO-TANK] Auto-moving freshly boarded player into CommanderSeat (mode=%d veh=%s)"):format(
                    tonumber(b.opt.SoloTankMode) or 0, tostring(short(foundVeh))))
            end
        end
    end
    local function mobilize(b,c,now,crewMode,auto)
        crewMode=tonumber(crewMode) or 1
        c.mesh=get(c.actor,"VehicleMesh")
        if not obj(c.mesh) then c.mesh=get(c.actor,"Mesh") end
        if not obj(c.mesh) then c.mesh=get(c.actor,"RootComponent") end
        if not obj(c.mesh) then return false end
        c.motor=read(function()return c.actor:GetMovementComponent()end)
        if not obj(c.motor) then c.motor=get(c.actor,"VehicleMovement") end
        if crewMode==0 then
            c.crewMode=0;c.emptyOnly=true;c.claimed=true;c.ai=false;c.auto=nil
            disableInactivity(c.actor)
            retireTankCrew(b,c,true)
            syncTeamBudgets(b,now)
            note("vehicle ready empty "..c.name.." team="..c.team)
            return true
        end
        c.crewMode=crewMode;c.emptyOnly=false;c.ai=true;c.auto=auto;c.start=now
        disableInactivity(c.actor)
        pcall(function()
            c.mesh:SetSimulatePhysics(true)
            c.mesh:WakeAllRigidBodies()
        end)
        -- Immediately conserve total bot count: evict 2 highest-ordinal infantry slots BEFORE seating tank crew!
        syncTeamBudgets(b,now)
        c.crewCheckAt=0
        maintainTankCrew(b,c,now)
        note(("armor crew active %s team=%d mode=%d auto=%s"):format(c.name,c.team,crewMode,tostring(auto==true)))
        return true
    end
    local function safeTankSpotFromEnemy(b,t,cand,relaxed)
        local minInf=relaxed and 5500 or 8000
        local maxTankLos=relaxed and 16000 or 26000
        if b.here and b.side~=t and dist(b.here,cand)<8000 then return false end
        for _,u in ipairs(b.slots) do
            if u.alive and u.team~=t and u.pos and dist(u.pos,cand)<minInf then return false end
        end
        for _,v in pairs(b.vehicles) do
            if v.tank and v.team~=t and v.pos and obj(v.actor) then
                local d=dist(v.pos,cand)
                if d<(relaxed and 9000 or 12000) then return false end
                if not relaxed and d<maxTankLos then
                    local hit=b.sys:LineTraceSingle(b.gm,step(v.pos,0,0,220),step(cand,0,0,220),0,false,{v.actor},0,{},true,clearColor,clearColor,0)
                    if not hit then return false end -- in enemy tank LOS (relaxed on pass 2/3 so open maps like Kursk don't dump to HQ!)
                end
            end
        end
        return true
    end
    local function armorFrontPoint(b,t,overrideGoal,customDists,excludePos)
        local td=b.director and b.director.teams[t]
        local hqPos,hqYaw=nearest(b,t)
        if not hqPos then return end
        -- Anchor directly on the active battle frontline axis (goal -> ownHQ) using configurable TankSpawnDist
        -- (default 360m, clamped safely into [120m, max(180m, dist(goal, hqPos) - 35m)] so small maps stay in-bounds).
        local goal=overrideGoal or (td and td.atk and td.atk.at) or (td and td.def and td.def.at) or field(b,t)
        if not goal then return hqPos,hqYaw,"hq" end
        local backYaw=bearing(goal,hqPos)
        local fwdYaw=bearing(hqPos,goal)
        local sideYaw=backYaw+math.pi*.5
        local goalToHq=dist(goal,hqPos)
        local minD=12000
        local maxD=math.max(18000,goalToHq-3500)
        local baseCm=((b.opt and b.opt.TankSpawnDist) or 360)*100
        local function interpZ(d)
            local frac=clamp(d/math.max(1000,goalToHq),0,1)
            return goal.Z+(hqPos.Z-goal.Z)*frac
        end
        local function buildDists(rawList)
            local out,seen={},{}
            local function add(d)
                local cd=math.floor(clamp(d,minD,maxD)+0.5)
                if not seen[cd] then seen[cd]=true; out[#out+1]=cd end
            end
            for _,d in ipairs(rawList) do add(d) end
            if #out<3 then
                add(maxD-3000)
                add(maxD-6000)
                add(minD)
            end
            return out
        end
        local dists=buildDists(customDists or {baseCm,baseCm-3000,baseCm+3000,baseCm+6000,baseCm-6000,baseCm+10000})
        local lats={0,2200,-2200,4500,-4500,6800,-6800,9200,-9200}
        local function tooCloseToRecentSpawn(cand)
            if excludePos and dist(excludePos,cand)<6000 then return true end
            local hist=b.lastTankSpawns and b.lastTankSpawns[t]
            if not hist then return false end
            for _,prev in ipairs(hist) do
                if prev and dist(prev,cand)<1400 then return true end
            end
            return false
        end
        for pass=1,2 do
            local relaxed=(pass==2)
            for _,d in ipairs(dists) do
                local zEst=interpZ(d)
                for _,lat in ipairs(lats) do
                    local raw=step(aim(goal,backYaw,d),math.cos(sideYaw)*lat,math.sin(sideYaw)*lat)
                    raw.Z=zEst
                    if isInsidePlayableMap(b,raw,4500) and not (excludePos and dist(excludePos,raw)<6000) then
                        local at=footprint(b,raw,fwdYaw,relaxed,4500)
                        if at and (pass~=1 or not tooCloseToRecentSpawn(at)) and safeTankSpotFromEnemy(b,t,at,relaxed) then
                            note(("armorfront team=%d pass=%d dist=%.0fm base=%.0fm at=(%.0f,%.0f)"):format(
                                t,pass,dist(at,goal)*.01,baseCm*.01,at.X,at.Y))
                            return at,bearing(at,goal),"armorfront"
                        end
                    end
                end
            end
        end
        -- Pass 3: wide 12-azimuth friendly-hemisphere search (fixes dense forest/cliff maps like Hill 400 / Omaha!)
        local pass3Dists=buildDists(customDists or {baseCm-4000,baseCm,baseCm+6000,baseCm+12000,baseCm+18000})
        for _,d in ipairs(pass3Dists) do
            local zEst=interpZ(d)
            for _,ao in ipairs({0,.35,-.35,.70,-.70,1.05,-1.05,1.40,-1.40,1.75,-1.75}) do
                local raw=aim(goal,backYaw+ao,d)
                raw.Z=zEst
                if isInsidePlayableMap(b,raw,4500) and not (excludePos and dist(excludePos,raw)<6000) then
                    local at=footprint(b,raw,bearing(raw,goal),true,4500)
                    if at and safeTankSpotFromEnemy(b,t,at,true) then
                        note(("armorfront team=%d pass=3 dist=%.0fm base=%.0fm at=(%.0f,%.0f)"):format(
                            t,dist(at,goal)*.01,baseCm*.01,at.X,at.Y))
                        return at,bearing(at,goal),"armorfront"
                    end
                end
            end
        end
        return hqPos,hqYaw,"hq"
    end
    -- Tank Battle Mode: dispersed perimeter spawning JUST OUTSIDE the active objective's 4-grid block
    -- (2x2 grid = 400m x 400m, half-extent = 200m), strictly inside playable map bounds & out of water!
    -- Concentrates spawns cleanly around 220m..360m on the team's approach & left/right flanks so tanks
    -- roll right into battle without getting scattered across the entire 1200m map frontage or back at HQ!
    local function dispersedTankSpawnPoint(b,t,overrideGoal,excludePos)
        local td=b.director and b.director.teams[t]
        local bases=b.state and getBases(b.state,b.map) or nil
        local teamBays={}
        for _,h in ipairs(b.bays or {}) do
            if h.team==t then teamBays[#teamBays+1]=h end
        end
        if #teamBays==0 and bases and bases[t] then
            for _,h in ipairs(bases[t]) do teamBays[#teamBays+1]=h end
        end
        local hqPos,hqYaw=nearest(b,t)
        if not hqPos then return end
        local goal=overrideGoal or (td and td.atk and td.atk.at) or (td and td.def and td.def.at) or field(b,t)
        if not goal then return hqPos,hqYaw,"hq" end

        b.tbSpawnLaneIdx=b.tbSpawnLaneIdx or {[1]=0,[2]=0}
        b.tbSpawnLaneIdx[t]=b.tbSpawnLaneIdx[t]+1

        local backYaw=bearing(goal,hqPos)
        local fwdYaw=bearing(hqPos,goal)
        local goalToHq=dist(goal,hqPos)
        -- 4-grid block half-extent is 200m (20000cm); place perimeter ring just OUTSIDE it (215m..360m)!
        local minD=20500
        local maxD=math.max(24000,math.min(40000,goalToHq-2500))
        local function interpZ(d)
            local frac=clamp(d/math.max(1000,goalToHq),0,1)
            return goal.Z+(hqPos.Z-goal.Z)*frac
        end
        local depthShift=((b.tbSpawnLaneIdx[t]%3)-1)*2400 -- -24m, 0m, +24m stagger
        local rawDists={24000+depthShift,26500,29500,22000,33000,36500,19500}
        local dists,seenD={},{}
        for _,d in ipairs(rawDists) do
            local cd=math.floor(clamp(d,minD,maxD)+0.5)
            if not seenD[cd] then seenD[cd]=true; dists[#dists+1]=cd end
        end

        -- 9 interleaved azimuth slots spanning -68 deg .. +68 deg around the 4-grid exterior on the
        -- friendly approach + left/right flanks (tight ~+-210m..+-320m around the 4-grid perimeter!)
        local baseAngles={0.0,-0.44,0.44,-0.86,0.86,-0.22,0.22,-1.18,1.18}
        local startSlot=((b.tbSpawnLaneIdx[t]-1)%#baseAngles)+1
        local slotAngles={}
        for i=0,#baseAngles-1 do
            local idx=((startSlot+i-1)%#baseAngles)+1
            slotAngles[#slotAngles+1]={ang=baseAngles[idx],slot=idx}
        end

        local safeMargin=4500

        local function clearOfFriendliesAndRecent(cand,minTankGap,minHistGap)
            if excludePos and dist(excludePos,cand)<6500 then return false end
            for _,v in pairs(b.vehicles or {}) do
                if v and v.tank and v.team==t and v.pos and live(v) and dist(v.pos,cand)<minTankGap then
                    return false
                end
            end
            local hist=b.lastTankSpawns and b.lastTankSpawns[t]
            if hist then
                for _,prev in ipairs(hist) do
                    if prev and dist(prev,cand)<minHistGap then return false end
                end
            end
            return true
        end

        local passSpecs={
            {relaxed=false,tankGap=5200,histGap=4200},
            {relaxed=true, tankGap=3400,histGap=2800},
            {relaxed=true, tankGap=2200,histGap=1800},
            {relaxed=true, tankGap=1400,histGap=1200},
        }
        for pIdx,ps in ipairs(passSpecs) do
            for _,sl in ipairs(slotAngles) do
                local az=backYaw+sl.ang
                for _,d in ipairs(dists) do
                    local raw=aim(goal,az,d)
                    raw.Z=interpZ(d)
                    if isInsidePlayableMap(b,raw,safeMargin)
                        and clearOfFriendliesAndRecent(raw,ps.tankGap*0.8,ps.histGap*0.8) then
                        local at=footprint(b,raw,bearing(raw,goal),ps.relaxed,4500)
                        if at and isInsidePlayableMap(b,at,safeMargin-500)
                            and not isPointOrHaloUnderwater(b,b.gm,at,450)
                            and clearOfFriendliesAndRecent(at,ps.tankGap,ps.histGap)
                            and safeTankSpotFromEnemy(b,t,at,ps.relaxed) then
                            note(("[TANK-BATTLE-SPAWN] team=%d slot=%d(ang=%.0fdeg) pass=%d dist=%.0fm at=(%.0f,%.0f)"):format(
                                t,sl.slot,math.deg(sl.ang),pIdx,dist(at,goal)*.01,at.X,at.Y))
                            return at,bearing(at,goal),"tbdispersed"
                        end
                    end
                end
            end
        end

        -- Fallback: rotate across ALL 3 HQ bays so HQ reinforcements also stay dispersed & in-bounds!
        if #teamBays>0 then
            for i=0,#teamBays-1 do
                local bay=teamBays[((b.tbSpawnLaneIdx[t]+i-1)%#teamBays)+1]
                if bay and bay.at then
                    local at=footprint(b,bay.at,bearing(bay.at,goal),true,1000)
                    if at and clearOfFriendliesAndRecent(at,2200,1600) then
                        return at,bearing(at,goal),"tbhq_rot"
                    end
                end
            end
        end
        return armorFrontPoint(b,t,overrideGoal,nil,excludePos)
    end
    local function spgFirePoint(b,t,overrideGoal,modelName,excludePos)
        local low=tostring(modelName or ""):lower()
        local isShortRange=(low:find("churchill_avre",1,true)~=nil)
        local spgDists=isShortRange
            and {19500,18000,21000,16500,22000}
            or  {46000,42000,50000,38000,54000}
        return armorFrontPoint(b,t,overrideGoal,spgDists,excludePos)
    end
    local function rearGarrisonTankPoint(b,t,overrideGoal,excludePos,preferClosestToFront)
        local td=b.director and b.director.teams[t]
        local goal=overrideGoal or (td and td.atk and td.atk.at) or (td and td.def and td.def.at) or field(b,t)
        local hqPos,hqYaw=nearest(b,t)
        local baseCm=((b.opt and b.opt.TankSpawnDist) or 360)*100
        local rearGars={}
        if goal and obj(b.state) then
            local spawns=read(function() return b.state.RegisteredSpawns end)
            for i=1,nitems(spawns,512) do
                local a=spawns[i]
                if kind(a,"/Script/HLL.Garrison") and read(function() return a.m_OwningTeam==t and not a:IsSpawningBlocked() end,false) then
                    local gp=loc(a)
                    if gp then
                        local dGoal=dist(gp,goal)
                        if dGoal>=10000 and dGoal<=55000 then
                            local friendlyHemi=true
                            if hqPos then
                                local dotH=(gp.X-goal.X)*(hqPos.X-goal.X)+(gp.Y-goal.Y)*(hqPos.Y-goal.Y)
                                friendlyHemi=(dotH>0)
                            end
                            if friendlyHemi then
                                rearGars[#rearGars+1]={actor=a,pos=gp,dGoal=dGoal,score=math.abs(dGoal-baseCm)}
                            end
                        end
                    end
                end
            end
            if preferClosestToFront then
                table.sort(rearGars,function(a,c)
                    return a.dGoal<c.dGoal
                end)
            else
                table.sort(rearGars,function(a,c)
                    if a.score~=c.score then return a.score<c.score end
                    return a.dGoal<c.dGoal
                end)
            end
        end
        local radii={2500,4000,6000,8000}
        local azimuths={0,.45,-.45,.90,-.90,1.35,-1.35,1.80,-1.80,2.35,-2.35,math.pi}
        for _,gr in ipairs(rearGars) do
            local gp=gr.pos
            local fwdYaw=bearing(gp,goal)
            local backYaw=hqPos and bearing(gp,hqPos) or (fwdYaw+math.pi)
            for pass=1,2 do
                local relaxed=(pass==2)
                for _,r in ipairs(radii) do
                    for _,ao in ipairs(azimuths) do
                        local cand=aim(gp,backYaw+ao,r)
                        if not excludePos or dist(cand,excludePos)>=6000 then
                            local candYaw=bearing(cand,goal)
                            local at=footprint(b,cand,candYaw,relaxed)
                            if at and (not excludePos or dist(at,excludePos)>=6000) and safeTankSpotFromEnemy(b,t,at,relaxed) then
                                local yaw=bearing(at,goal)
                                note(("reargr team=%d source=reargr closest=%d grDist=%.0fm offset=%.0fm pass=%d at=(%.0f,%.0f)"):format(
                                    t,preferClosestToFront and 1 or 0,gr.dGoal*.01,dist(at,gp)*.01,pass,at.X,at.Y))
                                return at,yaw,"reargr"
                            end
                        end
                    end
                end
            end
        end
        local fPos,fYaw,fSrc=armorFrontPoint(b,t,overrideGoal,nil,excludePos)
        if fPos and fYaw then
            local srcTag=(fSrc=="armorfront") and "armorfront" or (fSrc or "hq")
            note(("reargr team=%d source=%s_fallback rearGRs=%d at=(%.0f,%.0f)"):format(
                t,srcTag,#rearGars,fPos.X,fPos.Y))
            return fPos,fYaw,srcTag
        end
        if hqPos and hqYaw then
            note(("reargr team=%d source=hq_fallback rearGRs=%d at=(%.0f,%.0f)"):format(
                t,#rearGars,hqPos.X,hqPos.Y))
            return hqPos,hqYaw,"hq"
        end
    end
    local function scanAllWreckActors(b)
        local out,seen={},{}
        for _,clsName in ipairs({"HLLVehicleWreck","VehicleWreck"}) do
            for _,a in ipairs(all(clsName)) do
                if obj(a) and sameWorld(b,a) then
                    local k=id(a)
                    if k and not seen[k] then
                        seen[k]=true
                        out[#out+1]={actor=a,key=k}
                    end
                end
            end
        end
        return out
    end
    local function initStaticWrecks(b)
        if b.initialMapWrecksScanned or not obj(b.state) then return end
        b.initialMapWrecksScanned=true
        b.initialMapWrecks=b.initialMapWrecks or {}
        local count=0
        for _,item in ipairs(scanAllWreckActors(b)) do
            b.initialMapWrecks[item.key]=true
            count=count+1
        end
        note(("initialMapWrecks whitelisted=%d"):format(count))
    end
    local function destroyDynamicWreck(a)
        if not obj(a) then return false end
        pcall(function() a:SetActorHiddenInGame(true) end)
        pcall(function() a:SetActorEnableCollision(false) end)
        pcall(function()
            local children={}
            if a.GetAttachedActors then
                a:GetAttachedActors(children,true)
                for i=1,(type(children)=="table" and #children or 0) do
                    local ch=children[i]
                    if obj(ch) then
                        pcall(function() ch:SetActorHiddenInGame(true); ch:SetActorEnableCollision(false) end)
                    end
                end
            end
        end)
        return pcall(function() a:K2_DestroyActor() end)
    end
    local function manageDynamicWrecks(b,now)
        initStaticWrecks(b)
        if now<(b.dynWreckScanAt or 0) then return end
        b.dynWreckScanAt=now+8.0 -- C++ R16 handles dead tank wrecks; Lua fallback runs gently every 8s
        b.dynamicWrecks=b.dynamicWrecks or {}
        local wl=b.initialMapWrecks or {}
        for _,item in ipairs(scanAllWreckActors(b)) do
            local k,a=item.key,item.actor
            if not wl[k] and not b.dynamicWrecks[k] then
                local srvTime=tonumber(get(a,"ServerSpawnedTime"))
                b.dynamicWrecks[k]={
                    actor=a,
                    key=k,
                    pos=loc(a),
                    bornAt=now,
                    srvTime=srvTime or now,
                    destroyAt=now+12.0,
                    name=short(a)
                }
            end
        end
        local active={}
        for wk,w in pairs(b.dynamicWrecks) do
            if not obj(w.actor) or (w.key and id(w.actor)~=w.key) then
                b.dynamicWrecks[wk]=nil
            elseif now>=(w.destroyAt or 0) then
                local okD=destroyDynamicWreck(w.actor)
                note(("destroyed dynamic VehicleWreck %s reason=ttl ok=%s"):format(tostring(w.name or wk),tostring(okD)))
                b.dynamicWrecks[wk]=nil
            else
                active[#active+1]=w
            end
        end
        if #active>3 then
            table.sort(active,function(a,c)
                if a.bornAt~=c.bornAt then return a.bornAt<c.bornAt end
                if (a.srvTime or 0)~=(c.srvTime or 0) then return (a.srvTime or 0)<(c.srvTime or 0) end
                return tostring(a.key)<tostring(c.key)
            end)
            local excess=#active-3
            for i=1,excess do
                local w=active[i]
                local okD=destroyDynamicWreck(w.actor)
                note(("destroyed dynamic VehicleWreck %s reason=cap(%d>3) ok=%s"):format(tostring(w.name or w.key),#active,tostring(okD)))
                b.dynamicWrecks[w.key]=nil
            end
        end
    end
    local function sweepWrecksNear(b,pos,radius)
        initStaticWrecks(b)
        radius=radius or 3500
        local swept=0
        -- 1. Immediately destroy any tracked dead tank wrecks within radius (or all if pos is nil)
        if b.deadWrecks then
            for wk,w in pairs(b.deadWrecks) do
                if not obj(w.actor) or (w.key and id(w.actor)~=w.key) then
                    b.deadWrecks[wk]=nil
                else
                    local wp=loc(w.actor) or w.pos
                    if not pos or not wp or dist(wp,pos)<=radius then
                        destroyDynamicWreck(w.actor)
                        b.deadWrecks[wk]=nil
                        swept=swept+1
                    end
                end
            end
        end
        -- 2. Immediately destroy any tracked/live dynamic AHLLVehicleWreck actors within radius (skipping initialMapWrecks)
        local wl=b.initialMapWrecks or {}
        if b.dynamicWrecks then
            for wk,w in pairs(b.dynamicWrecks) do
                if not obj(w.actor) or (w.key and id(w.actor)~=w.key) then
                    b.dynamicWrecks[wk]=nil
                elseif not wl[wk] then
                    local wp=loc(w.actor) or w.pos
                    if not pos or not wp or dist(wp,pos)<=radius then
                        destroyDynamicWreck(w.actor)
                        b.dynamicWrecks[wk]=nil
                        swept=swept+1
                    end
                end
            end
        end
        for _,item in ipairs(scanAllWreckActors(b)) do
            local k,a=item.key,item.actor
            if not wl[k] then
                local ap=loc(a)
                if not pos or (ap and dist(ap,pos)<=radius) then
                    destroyDynamicWreck(a)
                    if b.dynamicWrecks then b.dynamicWrecks[k]=nil end
                    swept=swept+1
                end
            end
        end
        if not pos then return swept end
        -- 3. Scan HLLVehicle & BaseTank actors in current world for destroyed/wrecked hulls within radius
        local seen={}
        local humanPawn=obj(b.pc) and read(function() return b.pc:K2_GetPawn() end) or nil
        for _,clsName in ipairs({"HLLVehicle","BaseTank"}) do
            for _,a in ipairs(all(clsName)) do
                if obj(a) and sameWorld(b,a) then
                    local k=id(a)
                    if k and not seen[k] then
                        seen[k]=true
                        local tracked=b.vehicles and b.vehicles[k]
                        local isLiveTracked=tracked and live and live(tracked)
                        if not isLiveTracked then
                            local humanInside=obj(humanPawn) and (same(a,humanPawn)
                                or read(function() return same(humanPawn:GetCurrentSeat():GetSeatOwner(),a) end,false))
                            if not humanInside then
                                local ap=loc(a)
                                if ap and dist(ap,pos)<=radius then
                                    local hc=read(function() return a:GetArmourHealthComponent() end)
                                    local isDead=(get(a,"bIsDestroyed")==true)
                                        or (get(a,"bWrecked")==true)
                                        or (obj(hc) and read(function() return hc:IsAlive()==false end,false))
                                        or (obj(hc) and (function()
                                            local h=get(hc,"Health") or get(hc,"CurrentHealth") or get(hc,"HullHealth")
                                            return type(h)=="number" and h<=0
                                        end)())
                                        or short(a):lower():find("wreck",1,true)~=nil
                                        or model(a):find("wreck",1,true)~=nil
                                    if isDead then
                                        if tracked then
                                            if tracked.seats then for sk in pairs(tracked.seats) do b.seats[sk]=nil end end
                                            retireTankCrew(b,tracked,true)
                                            b.vehicles[k]=nil
                                        end
                                        if b.deadWrecks then b.deadWrecks[k]=nil end
                                        destroyDynamicWreck(a)
                                        swept=swept+1
                                    end
                                end
                            end
                        end
                    end
                end
            end
        end
        if swept>0 then
            note(("sweepWrecksNear destroyed=%d within %.0fm of (%.0f,%.0f)"):format(swept,radius*.01,pos.X,pos.Y))
        end
        return swept
    end
    local function mapClimate(mapName)
        local m=tostring(mapName or ""):lower()
        if m:find("foy",1,true) or m:find("kharkov",1,true) or m:match("^kha_")
            or m:find("elsenborn",1,true) or m:match("^ebr_") or m:match("^elr_")
            or m:find("balaton",1,true) or m:match("^blt_") or m:find("blt_",1,true) or m:match("^bal_") then
            return "winter"
        elseif m:find("elalamein",1,true) or m:match("^ela_") or m:find("tobruk",1,true) or m:match("^tob_") or m:find("tob_",1,true) then
            return "desert"
        end
        return "std"
    end
    -- Faction x Climate x Tier pools verified against vehicles.tsv (excludes casemate SPGs brummbar/bishop & assault HE-only sherman_105m/churchill_avre)
    local TANK_POOLS={
        GER={
            light={
                winter={{"bp_luchswinter_c"},{"bp_luchs_c"}},
                desert={{"bp_luchs_na_c"},{"bp_luchs_c"}},
                std={{"bp_luchs_c"},{}}
            },
            medium={
                winter={{"bp_panzerivwinter_c"},{"bp_panzeriv_c"}},
                desert={{"bp_panzeriv_na_c"},{"bp_panzeriv_c"}},
                std={{"bp_panzeriv_c"},{}}
            },
            heavy={
                winter={{"bp_tigerwinter_c","bp_pantherwinter_max_c"},{"bp_tiger_c","bp_panther_max_c"}},
                desert={{"bp_tiger_na_c","bp_panther_na_c"},{"bp_tiger_c","bp_panther_max_c"}},
                std={{"bp_tiger_c","bp_panther_max_c"},{}}
            }
        },
        US={
            light={
                winter={{"bp_stuartwinter_c"},{"bp_stuart_c","bp_stuart_can_c","bp_m3_stuart_honey_c"}},
                desert={{"bp_m3_stuart_honey_c","bp_stuart_c"},{"bp_stuart_can_c"}},
                std={{"bp_stuart_c"},{"bp_stuart_can_c","bp_m3_stuart_honey_c"}}
            },
            medium={
                winter={{"bp_shermanwinter_m4a3_75_w_c"},{"bp_sherman_m4a3_75_w_c","bp_sherman_m4a1_c"}},
                desert={{"bp_sherman_m4a3_75_w_c","bp_sherman_m4a1_c"},{}},
                std={{"bp_sherman_m4a3_75_w_c","bp_sherman_m4a1_c"},{"bp_sherman_m4a3_75_w_can_c"}}
            },
            heavy={
                winter={{"bp_shermanwinter_jumbo_76mm_c","bp_shermanwinter_jumbo_75mm_c"},{"bp_sherman_jumbo_76mm_c","bp_sherman_jumbo_75mm_c"}},
                desert={{"bp_sherman_jumbo_76mm_c","bp_sherman_jumbo_75mm_c"},{}},
                std={{"bp_sherman_jumbo_76mm_c","bp_sherman_jumbo_75mm_c"},{}}
            }
        },
        RU={
            light={
                winter={{"bp_t70_winter_c"},{"bp_t70_c"}},
                desert={{"bp_t70_c"},{}},
                std={{"bp_t70_c"},{}}
            },
            medium={
                winter={{"bp_t34_77_winter_c"},{"bp_t34_76_c"}},
                desert={{"bp_t34_76_c"},{}},
                std={{"bp_t34_76_c"},{}}
            },
            heavy={
                winter={{"bp_is_1_winter_c"},{"bp_is_1_c"}},
                desert={{"bp_is_1_c"},{}},
                std={{"bp_is_1_c"},{"bp_is_1_winter_c"}}
            }
        },
        COM={
            light={
                winter={{"bp_tetrarch_c"},{"bp_m3_stuart_honey_c"}},
                desert={{"bp_tetrarch_na_c","bp_m3_stuart_honey_c"},{"bp_tetrarch_c"}},
                std={{"bp_tetrarch_c"},{"bp_m3_stuart_honey_c"}}
            },
            medium={
                winter={{"bp_cromwell_c"},{"bp_crusader_c"}},
                desert={{"bp_cromwell_na_c","bp_crusader_c"},{"bp_cromwell_c"}},
                std={{"bp_cromwell_c","bp_crusader_c"},{}}
            },
            heavy={
                winter={{"bp_churchillmk7_c","bp_firefly_c"},{"bp_churchill_c"}},
                desert={{"bp_churchillmk7_c","bp_firefly_na_c"},{"bp_churchill_c","bp_firefly_c"}},
                std={{"bp_churchillmk7_c","bp_firefly_c"},{"bp_churchill_c"}}
            }
        }
    }
    -- Dedicated Recon / Armored Car pools per faction & climate (Tank Battle Recon category)
    local RECON_POOLS={
        GER={
            winter={{"bp_pumawinter_c"},{"bp_puma_c"}},
            desert={{"bp_puma_na_c"},{"bp_puma_c"}},
            std={{"bp_puma_c"},{}}
        },
        US={
            winter={{"bp_greyhoundwinter_c"},{"bp_greyhound_c"}},
            desert={{"bp_greyhound_c"},{"bp_greyhoundwinter_c"}},
            std={{"bp_greyhound_c"},{}}
        },
        RU={
            winter={{"bp_ba_10_winter_c"},{"bp_ba_10_c"}},
            desert={{"bp_ba_10_c"},{}},
            std={{"bp_ba_10_c"},{}}
        },
        COM={
            winter={{"bp_daimler_c","bp_daimler_can_c"},{"bp_daimler_na_c"}},
            desert={{"bp_daimler_na_c"},{"bp_daimler_c"}},
            std={{"bp_daimler_c","bp_daimler_can_c"},{"bp_daimler_na_c"}}
        }
    }
    local function tbVehicleCategory(name,isSpg,isRecon)
        local s=tostring(name or ""):lower()
        if isSpg or isSpgModel(s) then return "spg" end
        if isRecon or s:find("puma",1,true) or s:find("greyhound",1,true) or s:find("ba_10",1,true) or s:find("daimler",1,true) then
            return "recon"
        end
        if s:find("luchs",1,true) or s:find("stuart",1,true) or s:find("t70",1,true) or s:find("tetrarch",1,true) then
            return "light"
        end
        if s:find("tiger",1,true) or s:find("panther",1,true) or s:find("jumbo",1,true) or s:find("is_1",1,true)
            or s:find("churchill",1,true) or s:find("firefly",1,true) then
            return "heavy"
        end
        return "medium"
    end
    local function isTbCategoryAllowed(b,cat)
        local o=b and b.opt
        if not o then return true end
        if cat=="spg" then return o.TankBattleAllowSpg==1 end
        if cat=="recon" then return o.TankBattleAllowRecon==1 end
        if cat=="light" then return o.TankBattleAllowLight==1 end
        if cat=="medium" then return o.TankBattleAllowMedium==1 end
        if cat=="heavy" then return o.TankBattleAllowHeavy==1 end
        return true
    end
    -- Dedicated AI SPG (Self-Propelled Artillery) pools per faction & climate (max 1/faction, excluded from tank caps)
    local SPG_POOLS={
        GER={
            winter={{"bp_strumpanzer_iv_brummbar_wintervariant_c"},{"bp_strumpanzer_iv_brummbar_c","bp_panzeriii_c"}},
            desert={{"bp_panzeriii_c"},{"bp_strumpanzer_iv_brummbar_c"}},
            std={{"bp_strumpanzer_iv_brummbar_c"},{"bp_panzeriii_c"}}
        },
        US={
            winter={{"bp_sherman_105m_wintervariant_c"},{"bp_sherman_105m_c"}},
            desert={{"bp_sherman_105m_c"},{"bp_sherman_105m_wintervariant_c"}},
            std={{"bp_sherman_105m_c"},{"bp_sherman_105m_wintervariant_c"}}
        },
        RU={
            winter={{"bp_kv-2_wintervariant_c"},{"bp_kv-2_c"}},
            desert={{"bp_kv-2_c"},{"bp_kv-2_wintervariant_c"}},
            std={{"bp_kv-2_c"},{"bp_kv-2_wintervariant_c"}}
        },
        COM={
            winter={{"bp_churchill_avre_c","bp_churchill_avre_can_c"},{"bp_bishop_c"}},
            desert={{"bp_bishop_c"},{"bp_churchill_avre_c"}},
            std={{"bp_churchill_avre_c","bp_churchill_avre_can_c"},{"bp_bishop_c"}}
        }
    }
    local function shuffledCopy(list)
        local out={}
        for i=1,#list do out[i]=list[i] end
        for i=#out,2,-1 do
            local j=math.random(i)
            out[i],out[j]=out[j],out[i]
        end
        return out
    end
    local function tiersForSetting(tierVal,forBalance)
        local tv=math.max(0,math.min(6,math.floor(tonumber(tierVal) or 0)))
        if tv==0 then
            return forBalance and {"heavy"} or {"medium"}
        elseif tv==1 then
            return {"light"}
        elseif tv==2 then
            return {"medium"}
        elseif tv==3 then
            if forBalance then return {"medium"} end
            return (math.random()<0.5) and {"light","medium"} or {"medium","light"}
        elseif tv==4 then
            if forBalance then return {"heavy"} end
            return (math.random()<0.5) and {"medium","heavy"} or {"heavy","medium"}
        elseif tv==5 then
            return {"heavy"}
        else -- 6: All Tiers Mixed
            if forBalance then return {"heavy"} end
            local r=math.random()
            if r<0.25 then return {"light","medium","heavy"}
            elseif r<0.70 then return {"medium","heavy","light"}
            else return {"heavy","medium","light"} end
        end
    end
    local function tankCandidatesFor(b,t,forBalance)
        local fi=effectiveFactionInfo(b,t,b.map)
        local f=fi.code
        local clim=fi.desert and "desert" or mapClimate(b.map)
        local fPool=TANK_POOLS[f] or TANK_POOLS.US
        local tierVal=(b.opt and b.opt.TankTier) or 0
        local tierOrder=tiersForSetting(tierVal,forBalance)
        local out,seen={},{}
        if ModHost and ModHost.hasConversion then
            if not ModHost.armorEnabled then return {},"none" end
            local mPools={}
            local lp=fPool.light and (fPool.light[clim] or fPool.light.std)
            local rp=(RECON_POOLS[f] or RECON_POOLS.US)
            rp=rp and (rp[clim] or rp.std)
            if lp then for _,nm in ipairs(lp[1] or {}) do mPools[#mPools+1]=nm end; for _,nm in ipairs(lp[2] or {}) do mPools[#mPools+1]=nm end end
            if rp then for _,nm in ipairs(rp[1] or {}) do mPools[#mPools+1]=nm end; for _,nm in ipairs(rp[2] or {}) do mPools[#mPools+1]=nm end end
            for _,nm in ipairs(shuffledCopy(mPools)) do
                if not seen[nm] and ModHost.isVehicleAllowed(t,nm) then seen[nm]=true; out[#out+1]=nm end
            end
            return out,"light"
        end
        for _,tierName in ipairs(tierOrder) do
            local tPool=fPool[tierName]
            local pair=tPool and (tPool[clim] or tPool.std)
            if pair then
                for _,nm in ipairs(shuffledCopy(pair[1] or {})) do
                    if not seen[nm] and hasRotatingTurret(nm) then seen[nm]=true; out[#out+1]=nm end
                end
                for _,nm in ipairs(pair[2] or {}) do
                    if not seen[nm] and hasRotatingTurret(nm) then seen[nm]=true; out[#out+1]=nm end
                end
            end
        end
        return out,tierOrder[1] or "medium"
    end
    local function tankBattleCandidatesFor(b,t,plan)
        local fi=effectiveFactionInfo(b,t,b.map)
        local f=fi.code
        local clim=fi.desert and "desert" or mapClimate(b.map)
        local fPool=TANK_POOLS[f] or TANK_POOLS.US
        local o=b and b.opt or {}
        local allow={
            spg=(o.TankBattleAllowSpg~=0),
            recon=(o.TankBattleAllowRecon~=0),
            light=(o.TankBattleAllowLight~=0),
            medium=(o.TankBattleAllowMedium~=0),
            heavy=(o.TankBattleAllowHeavy~=0),
        }
        if not (allow.spg or allow.recon or allow.light or allow.medium or allow.heavy) then
            allow.spg=true;allow.recon=true;allow.light=true;allow.medium=true;allow.heavy=true
        end
        local lPct=(plan and plan.L) or 20
        local mPct=(plan and plan.M) or 45
        local hPct=(plan and plan.H) or 35
        -- Weight ONLY enabled categories cleanly; disabled categories NEVER enter candidates!
        local weighted={}
        local totalW=0
        local function addCat(cat,w)
            if allow[cat] then
                local ww=math.max(1,w)
                weighted[#weighted+1]={cat=cat,w=ww}
                totalW=totalW+ww
            end
        end
        addCat("heavy",hPct)
        addCat("medium",mPct)
        addCat("light",lPct)
        addCat("recon",math.max(12,math.floor(lPct*0.85)))
        addCat("spg",math.max(12,math.floor(mPct*0.45)))
        local roll=math.random()*math.max(1,totalW)
        local pickedIdx=1
        local acc=0
        for i,item in ipairs(weighted) do
            acc=acc+item.w
            if roll<=acc then pickedIdx=i;break end
        end
        local tierOrder={weighted[pickedIdx].cat}
        for i,item in ipairs(weighted) do
            if i~=pickedIdx then tierOrder[#tierOrder+1]=item.cat end
        end
        local out,seen={},{}
        for _,cat in ipairs(tierOrder) do
            local pair=nil
            if cat=="spg" then
                local sp=SPG_POOLS[f] or SPG_POOLS.US
                pair=sp and (sp[clim] or sp.std)
            elseif cat=="recon" then
                local rp=RECON_POOLS[f] or RECON_POOLS.US
                pair=rp and (rp[clim] or rp.std)
            else
                local tp=fPool[cat]
                pair=tp and (tp[clim] or tp.std)
            end
            if pair then
                for _,nm in ipairs(shuffledCopy(pair[1] or {})) do
                    if not seen[nm] and (cat=="spg" or cat=="recon" or hasRotatingTurret(nm)) then seen[nm]=true; out[#out+1]=nm end
                end
                for _,nm in ipairs(pair[2] or {}) do
                    if not seen[nm] and (cat=="spg" or cat=="recon" or hasRotatingTurret(nm)) then seen[nm]=true; out[#out+1]=nm end
                end
            end
        end
        return out,tierOrder[1] or "medium"
    end
    local function readTankBattlePlan(b,now)
        local baseDef=(b.opt and b.opt.TankBattleBaseTanks) or 5
        local base1=(b.opt and b.opt.TankBattleBaseTanksTeam1) or baseDef
        local base2=(b.opt and b.opt.TankBattleBaseTanksTeam2) or baseDef
        local maxCap=(b.opt and b.opt.TankBattleMaxTanks) or 0
        local hardMax=(maxCap>0) and maxCap or 999
        b.tbPlan=b.tbPlan or {[1]={target=math.min(base1,hardMax),L=20,M=45,H=35,cd=18,surge=false,dom=0},[2]={target=math.min(base2,hardMax),L=20,M=45,H=35,cd=18,surge=false,dom=0}}
        if now<(b.tbPlanAt or 0) then return b.tbPlan end
        b.tbPlanAt=now+1.5
        local f=open("tank_battle_plan.txt")
        if not f then
            b.tbPlan[1].target=math.max(1,math.min(hardMax,base1))
            b.tbPlan[2].target=math.max(1,math.min(hardMax,base2))
            return b.tbPlan
        end
        local raw=f:read("*l")
        f:close()
        if not raw or raw=="" then return b.tbPlan end
        local p={}
        for tok in raw:gmatch("[^|]+") do p[#p+1]=tonumber(tok) end
        if #p>=15 then
            b.tbPlan[1]={target=math.max(1,math.min(hardMax,math.floor(p[2] or base1))),L=p[3] or 20,M=p[4] or 45,H=p[5] or 35,cd=math.max(4,p[6] or 18),surge=(p[7]==1),dom=p[8] or 0}
            b.tbPlan[2]={target=math.max(1,math.min(hardMax,math.floor(p[9] or base2))),L=p[10] or 20,M=p[11] or 45,H=p[12] or 35,cd=math.max(4,p[13] or 18),surge=(p[14]==1),dom=p[15] or 0}
        end
        return b.tbPlan
    end
    local function spgCandidatesFor(b,t)
        local fi=effectiveFactionInfo(b,t,b.map)
        local f=fi.code
        local clim=fi.desert and "desert" or mapClimate(b.map)
        local fPool=SPG_POOLS[f] or SPG_POOLS.US
        local pair=fPool[clim] or fPool.std
        local out,seen={},{}
        if pair then
            for _,nm in ipairs(shuffledCopy(pair[1] or {})) do
                if not seen[nm] then seen[nm]=true; out[#out+1]=nm end
            end
            for _,nm in ipairs(pair[2] or {}) do
                if not seen[nm] then seen[nm]=true; out[#out+1]=nm end
            end
        end
        return out
    end
    local VEHICLE_ALIASES={
        bp_panther6_c="bp_panther_max_c",
    }
    local HQ_VEHICLE_POOLS={
        GER={
            transport={std="bp_opelblitz_transport_c",winter="bp_opelblitzwinter_transport_c",desert="bp_opelblitz_transport_na_c"},
            supply={std="bp_opelblitz_supply_c",winter="bp_opelblitzwinter_supply_c",desert="bp_opelblitz_supply_na_c"},
            jeep={std="bp_kubelwagen_c",winter="bp_kubelwagenwinter_c",desert="bp_kubelwagen_na_c"},
            jeep_supply={std="bp_kubelwagen_supply_c",winter="bp_kubelwagenwinter_supply_c",desert="bp_kubelwagen_na_supply_c"},
            halftrack={std="bp_halftrack_ger_c",winter="bp_halftrackwinter_ger_c",desert="bp_halftrack_ger_na_c"},
            scout={std="bp_puma_c",winter="bp_pumawinter_c",desert="bp_puma_na_c"},
            light={std="bp_luchs_c",winter="bp_luchswinter_c",desert="bp_luchs_na_c"},
            medium={std="bp_panzeriv_c",winter="bp_panzerivwinter_c",desert="bp_panzeriv_na_c"},
            heavy={std="bp_tiger_c",winter="bp_tigerwinter_c",desert="bp_tiger_na_c"},
            spg={std="bp_strumpanzer_iv_brummbar_c",winter="bp_strumpanzer_iv_brummbar_wintervariant_c",desert="bp_panzeriii_c"},
        },
        US={
            transport={std="bp_gmcdeuce_transport_c",winter="bp_gmcdeucewinter_transport_c",desert="bp_gmcdeuce_transport_c"},
            supply={std="bp_gmcdeuce_supply_c",winter="bp_gmcdeucewinter_supply_c",desert="bp_gmcdeuce_supply_c"},
            jeep={std="bp_jeepus_c",winter="bp_jeepwinterus_c",desert="bp_jeepus_c"},
            jeep_supply={std="bp_jeepus_supply_c",winter="bp_jeepwinterus_supply_c",desert="bp_jeepus_supply_c"},
            halftrack={std="bp_halftrack_us_c",winter="bp_halftrackwinter_us_c",desert="bp_halftrack_us_c"},
            scout={std="bp_greyhound_c",winter="bp_greyhoundwinter_c",desert="bp_greyhound_c"},
            light={std="bp_stuart_c",winter="bp_stuartwinter_c",desert="bp_m3_stuart_honey_c"},
            medium={std="bp_sherman_m4a3_75_w_c",winter="bp_shermanwinter_m4a3_75_w_c",desert="bp_sherman_m4a3_75_w_c"},
            heavy={std="bp_sherman_jumbo_76mm_c",winter="bp_shermanwinter_jumbo_76mm_c",desert="bp_sherman_jumbo_76mm_c"},
            spg={std="bp_sherman_105m_c",winter="bp_sherman_105m_wintervariant_c",desert="bp_sherman_105m_c"},
        },
        RU={
            transport={std="bp_zis_5_transport_c",winter="bp_zis_5_transport_winter_c",desert="bp_zis_5_transport_c"},
            supply={std="bp_zis_5_supply_c",winter="bp_zis_5_supply_winter_c",desert="bp_zis_5_supply_c"},
            jeep={std="bp_gaz67_c",winter="bp_gaz68_winter_c",desert="bp_gaz67_c"},
            jeep_supply={std="bp_gaz67_supply_c",winter="bp_gaz67_winter_supply_c",desert="bp_gaz67_supply_c"},
            halftrack={std="bp_halftrack_ru_c",winter="bp_halftrack_ru_winter_c",desert="bp_halftrack_ru_c"},
            scout={std="bp_ba_10_c",winter="bp_ba_10_winter_c",desert="bp_ba_10_c"},
            light={std="bp_t70_c",winter="bp_t70_winter_c",desert="bp_t70_c"},
            medium={std="bp_t34_76_c",winter="bp_t34_77_winter_c",desert="bp_t34_76_c"},
            heavy={std="bp_is_1_c",winter="bp_is_1_winter_c",desert="bp_is_1_c"},
            spg={std="bp_kv-2_c",winter="bp_kv-2_wintervariant_c",desert="bp_kv-2_c"},
        },
        COM={
            transport={std="bp_bedford_transport_c",winter="bp_bedford_transport_c",desert="bp_bedford_transport_na_c"},
            supply={std="bp_bedford_supply_c",winter="bp_bedford_supply_c",desert="bp_bedford_supply_na_c"},
            jeep={std="bp_jeepcom_c",winter="bp_jeepcom_c",desert="bp_jeepcom_na_c"},
            jeep_supply={std="bp_jeepcom_supply_c",winter="bp_jeepcom_supply_c",desert="bp_jeepcom_na_supply_c"},
            halftrack={std="bp_halftrack_uk_c",winter="bp_halftrack_uk_c",desert="bp_halftrack_uk_na_c"},
            scout={std="bp_daimler_c",winter="bp_daimler_c",desert="bp_daimler_na_c"},
            light={std="bp_tetrarch_c",winter="bp_tetrarch_c",desert="bp_tetrarch_na_c"},
            medium={std="bp_cromwell_c",winter="bp_cromwell_c",desert="bp_cromwell_na_c"},
            heavy={std="bp_churchillmk7_c",winter="bp_churchillmk7_c",desert="bp_firefly_na_c"},
            spg={std="bp_churchill_avre_c",winter="bp_churchill_avre_c",desert="bp_bishop_c"},
        },
    }
    local function classifyVehicleArchetypeLua(nm)
        local s=tostring(nm or ""):lower()
        if s=="" then return nil end
        if s:find("halftrack",1,true) then return "halftrack" end
        if s:find("jeep",1,true) or s:find("kubel",1,true) or s:find("gaz67",1,true) or s:find("gaz68",1,true) then
            return s:find("supply",1,true) and "jeep_supply" or "jeep"
        end
        if s:find("opel",1,true) or s:find("gmc",1,true) or s:find("deuce",1,true) or s:find("zis",1,true) or s:find("bedford",1,true) or s:find("ford",1,true) then
            return s:find("supply",1,true) and "supply" or "transport"
        end
        if isSpgModel(s) then return "spg" end
        if s:find("puma",1,true) or s:find("greyhound",1,true) or s:find("ba_10",1,true) or s:find("daimler",1,true) then return "scout" end
        if s:find("luchs",1,true) or s:find("stuart",1,true) or s:find("t70",1,true) or s:find("tetrarch",1,true) then return "light" end
        if s:find("tiger",1,true) or s:find("panther",1,true) or s:find("jumbo",1,true) or s:find("is_1",1,true) or s:find("churchill",1,true) or s:find("firefly",1,true) then return "heavy" end
        if s:find("panzeriv",1,true) or s:find("sherman",1,true) or s:find("t34",1,true) or s:find("cromwell",1,true) or s:find("crusader",1,true) then return "medium" end
        return nil
    end
    local function classifyVehicleFactionLua(nm)
        local s=tostring(nm or ""):lower()
        local isNa=(s:find("_na",1,true)~=nil)
        if s:find("t34",1,true) or s:find("t70",1,true) or s:find("is_1",1,true) or s:find("kv-2",1,true) or s:find("ba_10",1,true) or s:find("zis",1,true) or s:find("gaz67",1,true) or s:find("gaz68",1,true) or s:find("_ru",1,true) then
            return "RU",false
        end
        if s:find("cromwell",1,true) or s:find("crusader",1,true) or s:find("churchill",1,true) or s:find("firefly",1,true) or s:find("tetrarch",1,true) or s:find("daimler",1,true) or s:find("bedford",1,true) or s:find("bishop",1,true) or s:find("jeepcom",1,true) or s:find("stuart_honey",1,true) or s:find("_uk",1,true) then
            return "COM",isNa
        end
        if s:find("panzer",1,true) or s:find("tiger",1,true) or s:find("panther",1,true) or s:find("luchs",1,true) or s:find("puma",1,true) or s:find("opel",1,true) or s:find("kubel",1,true) or s:find("brummbar",1,true) or s:find("_ger",1,true) then
            return "GER",isNa
        end
        if s:find("sherman",1,true) or s:find("stuart",1,true) or s:find("greyhound",1,true) or s:find("gmc",1,true) or s:find("jeepus",1,true) or s:find("jeepwinterus",1,true) or s:find("_us",1,true) or s:find("ford",1,true) then
            return "US",false
        end
        return nil,false
    end
    local function isVehicleCompletelyEmpty(b,a)
        if not obj(a) then return false end
        local humanPawn=obj(b.pc) and read(function() return b.pc:K2_GetPawn() end) or nil
        if obj(humanPawn) and (same(a,humanPawn) or read(function() return same(humanPawn:GetCurrentSeat():GetSeatOwner(),a) end,false)) then
            return false
        end
        for _,seatProp in ipairs({"DriverSeat","LoaderSeat","GunnerSeat","CommanderSeat","FrontPassengerSeat"}) do
            local s=get(a,seatProp)
            if obj(s) and obj(get(s,"CurrentOccupant")) then return false end
        end
        local passSeats=read(function() return a.PassengerSeats end)
        for i=1,nitems(passSeats,16) do
            local s=passSeats[i]
            if obj(s) and obj(get(s,"CurrentOccupant")) then return false end
        end
        return true
    end
    local function syncPrePlacedFactionVehicles(b,now)
        if not b or not b.opt then return end
        local zTeam=(b.opt.ZombieTeam==1 or b.opt.ZombieTeam==2) and b.opt.ZombieTeam or 0
        local modOn=(ModHost and ModHost.hasConversion) and true or false
        local modSkinOn=(ModHost and ModHost.active) and true or false
        if (b.opt.FactionTeam1 or 0)<=0 and (b.opt.FactionTeam2 or 0)<=0 and zTeam==0 and not modOn and not modSkinOn then return end
        if now<(b.hqVehSyncAt or 0) then return end
        b.hqVehSyncAt=now+2.0
        b.replacedPrePlaced=b.replacedPrePlaced or {}
        local spawners=all("HLLVehicleSpawner_PrePlaced")
        if #spawners==0 then return end
        scanClasses(b,now)
        for _,sp in ipairs(spawners) do
            if obj(sp) and sameWorld(b,sp) then
                local veh=read(function() return sp.MostRecentlySpawnedVehicle end)
                if obj(veh) and sameWorld(b,veh) then
                    local vk=id(veh)
                    local spTeam=read(function() return tonumber(sp.CurrentRespawnTeam) end) or teamOf(veh)
                    if zTeam~=0 and spTeam==zTeam then
                        local tracked=vk and b.vehicles and b.vehicles[vk] or nil
                        if tracked then
                            retireTankCrew(b,tracked,true)
                            if tracked.seats then for sk in pairs(tracked.seats) do b.seats[sk]=nil end end
                            b.vehicles[vk]=nil
                        end
                        pcall(function() veh:SetActorEnableCollision(false); veh:K2_DestroyActor() end)
                        pcall(function() sp.MostRecentlySpawnedVehicle=nil end)
                    elseif vk and not b.replacedPrePlaced[vk] then
                        local tracked=b.vehicles and b.vehicles[vk]
                        local isDead=(get(veh,"bIsDestroyed")==true) or (get(veh,"bWrecked")==true)
                            or read(function() return veh:GetArmourHealthComponent():IsAlive()==false end,false)
                        if not isDead and not (tracked and tracked.ai) and isVehicleCompletelyEmpty(b,veh) then
                            local team=read(function() return tonumber(sp.CurrentRespawnTeam) end) or teamOf(veh)
                            if team==1 or team==2 then
                                local fi,ov=effectiveFactionInfo(b,team,b.map)
                                if ov or modOn then
                                    local curModel=model(veh)
                                    local curCode,curDesert=classifyVehicleFactionLua(curModel)
                                    local arch=classifyVehicleArchetypeLua(curModel)
                                    local wantClim=fi.desert and "desert" or mapClimate(b.map)
                                    local modBlocked=modOn and not ModHost.isVehicleAllowed(team,curModel)
                                    if modBlocked and not ModHost.armorEnabled then
                                        if tracked then
                                            if tracked.seats then for sk in pairs(tracked.seats) do b.seats[sk]=nil end end
                                            b.vehicles[vk]=nil
                                        end
                                        pcall(function() veh:SetActorEnableCollision(false); veh:K2_DestroyActor() end)
                                        pcall(function() sp.MostRecentlySpawnedVehicle=nil end)
                                        botFixLog(("[MOD-VEH] Destroyed disallowed pre-placed vehicle %s team=%d (armor disabled)"):format(tostring(curModel),team))
                                    elseif arch and (modBlocked or curCode~=fi.code or (fi.desert and not curDesert and (fi.code=="GER" or fi.code=="COM"))) then
                                        local fPool=HQ_VEHICLE_POOLS[fi.code]
                                        local wantModel=fPool and fPool[arch] and (fPool[arch][wantClim] or fPool[arch].std) or nil
                                        if modOn and wantModel and not ModHost.isVehicleAllowed(team,wantModel) then
                                            local allowedCombat=ModHost.getAllowedCombatVehicles(team)
                                            wantModel=(#allowedCombat>0) and allowedCombat[1] or nil
                                        end
                                        if wantModel and wantModel~=curModel then
                                            local cls=catalog(b,wantModel)
                                            local pos=loc(veh)
                                            local yawDeg=read(function() return veh:K2_GetActorRotation().Yaw end,0) or 0
                                            if obj(cls) and pos then
                                                if tracked then
                                                    if tracked.seats then for sk in pairs(tracked.seats) do b.seats[sk]=nil end end
                                                    b.vehicles[vk]=nil
                                                end
                                                pcall(function() veh:SetActorEnableCollision(false) end)
                                                pcall(function() veh:K2_DestroyActor() end)
                                                local pose=trans(v3(pos.X,pos.Y,pos.Z+8),yawDeg*math.pi/180)
                                                local newVeh=create(b.game,b.gm,cls,pose,nil,3)
                                                if obj(newVeh) then
                                                    local okFin=pcall(function()
                                                        assign(newVeh,team)
                                                        finish(b.game,newVeh,pose)
                                                        assign(newVeh,team)
                                                        registerCar(b,newVeh,team)
                                                    end)
                                                    if okFin then
                                                        local nk=id(newVeh)
                                                        if nk then b.replacedPrePlaced[nk]=true end
                                                        pcall(function() sp.MostRecentlySpawnedVehicle=newVeh end)
                                                        if modSkinOn then pcall(ModHost.styleVehicle,b.state,newVeh,team) end
                                                        botFixLog(("[HLLFaction] HQ PrePlaced replaced team=%d old=%s -> new=%s arch=%s at=(%.0f,%.0f)"):format(
                                                            team,tostring(curModel),tostring(wantModel),tostring(arch),pos.X,pos.Y))
                                                    else
                                                        pcall(function() newVeh:K2_DestroyActor() end)
                                                    end
                                                end
                                            end
                                        elseif modBlocked then
                                            if tracked then
                                                if tracked.seats then for sk in pairs(tracked.seats) do b.seats[sk]=nil end end
                                                b.vehicles[vk]=nil
                                            end
                                            pcall(function() veh:SetActorEnableCollision(false); veh:K2_DestroyActor() end)
                                            pcall(function() sp.MostRecentlySpawnedVehicle=nil end)
                                            botFixLog(("[MOD-VEH] Destroyed disallowed pre-placed vehicle %s team=%d"):format(tostring(curModel),team))
                                        else
                                            if modSkinOn then pcall(ModHost.styleVehicle,b.state,veh,team) end
                                            b.replacedPrePlaced[vk]=true
                                        end
                                    else
                                        if modSkinOn then pcall(ModHost.styleVehicle,b.state,veh,team) end
                                        b.replacedPrePlaced[vk]=true
                                    end
                                else
                                    b.replacedPrePlaced[vk]=true
                                end
                            end
                        end
                    end
                end
            end
        end
    end
    local function normalizeVehicleKey(name)
        local key=tostring(name or ""):lower()
        return VEHICLE_ALIASES[key] or key
    end
    local function spawn(b,now,name,team,mode,pos,yaw,crewMode,auto,isCounterHeavy)
        local rawName=tostring(name or ""):lower()
        name=normalizeVehicleKey(rawName)
        if name~=rawName then note(("vehicle alias normalized %s -> %s"):format(rawName,name)) end
        local spec=b.models[name]
        if not spec or (team~=1 and team~=2) then return "BAD_MODEL" end
        crewMode=tonumber(crewMode) or 0
        if spec.family~="tank" and spec.family~="scout" then crewMode=0 end
        if crewMode~=0 and crewMode~=1 and crewMode~=2 then crewMode=1 end
        if spec.family=="tank" or spec.family=="scout" then initStaticWrecks(b) end
        scanClasses(b,now)
        local cls=catalog(b,name)
        if not obj(cls) then return "NO_CLASS "..name end
        if mode=="armorfront" then pos,yaw=armorFrontPoint(b,team)
        elseif mode=="tbdispersed" then pos,yaw=dispersedTankSpawnPoint(b,team)
        elseif mode=="spgfire" then pos,yaw=spgFirePoint(b,team,pos,name)
        elseif mode=="reargr" then pos,yaw=rearGarrisonTankPoint(b,team)
        elseif mode=="hq" then pos,yaw=nearest(b,team)
        elseif mode=="aim" or mode=="front" then pos,yaw=atPlayer(b,mode) end
        if not pos or not yaw then return "NO_POINT" end
        local isFrontMode=(mode=="armorfront" or mode=="tbdispersed" or mode=="spgfire" or mode=="reargr")
        local bMargin=isFrontMode and 4500 or ((mode=="hq") and 1000 or 0)
        if spec.family=="tank" or spec.family=="scout" then pcall(sweepWrecksNear,b,pos,3500) end
        local at=footprint(b,pos,yaw,mode~="hq" and not isFrontMode,bMargin)
        if not at then
            local dists=(mode=="hq" or isFrontMode) and {900,1650,2450,3300} or {320,650,1050,1550}
            for _,d in ipairs(dists) do
                for _,h in ipairs({0,.55,-.55,1.15,-1.15,1.8,-1.8,math.pi}) do
                    at=footprint(b,aim(pos,yaw+h,d),yaw,true,bMargin)
                    if at then break end
                end
                if at then break end
            end
        end
        if not at and isFrontMode then
            pos,yaw=nearest(b,team)
            if pos and yaw then
                if spec.family=="tank" or spec.family=="scout" then pcall(sweepWrecksNear,b,pos,3500) end
                at=footprint(b,pos,yaw,true,1000)
            end
        end
        if not at then return "BLOCKED" end
        if spec.family=="tank" or spec.family=="scout" then pcall(sweepWrecksNear,b,at,3500) end
        local pose=trans(at,yaw)
        local a=create(b.game,b.gm,cls,pose,nil,3)
        if not a then return "BLOCKED" end
        local ok,result=pcall(function()
            assign(a,team)
            finish(b.game,a,pose)
            assign(a,team)
            pcall(function() a:SetActorEnableCollision(true) end)
            local c=registerCar(b,a,team)
            if not c or not c.pos or (math.abs(c.pos.X)<1 and math.abs(c.pos.Y)<1 and math.abs(c.pos.Z)<1) or dist(c.pos,at)>1200 then return "INVALID" end
            c.team=team;c.created=true;c.keyName=c.keyName or name;c.isSpg=c.isSpg or isSpgActor(a,name);c.isRecon=c.isRecon or (spec.family=="scout")
            if isCounterHeavy then c.counterHeavy=true end
            if not mobilize(b,c,now,crewMode,auto) then return "NO_MOTOR" end
            if ModHost and ModHost.active then pcall(ModHost.styleVehicle,b.state,a,team) end
            if spec.family=="tank" or spec.family=="scout" then
                b.lastTankSpawns=b.lastTankSpawns or {}
                local hist=b.lastTankSpawns[team]
                if not hist then hist={}; b.lastTankSpawns[team]=hist end
                local spPos=c.pos or at
                if spPos then
                    table.insert(hist,1,v3(spPos.X,spPos.Y,spPos.Z))
                    local maxHist=isTankBattleMode(b) and math.min(12,math.max(6,(b.opt and b.opt.TankBattleBaseTanks) or 5)) or 2
                    while #hist>maxHist do table.remove(hist) end
                end
            end
            b.surveyRequested=true
            b.surveyAt=now+.25
            local tag=(crewMode==0) and " [空载]" or (crewMode==2 and " [AI仅炮手]" or " [AI双人]")
            return "OK "..name..tag
        end)
        if not ok or result:sub(1,2)~="OK" then
            local key=id(a)
            if key then
                local dead=b.vehicles[key]
                if dead and dead.seats then for sk in pairs(dead.seats) do b.seats[sk]=nil end end
                retireTankCrew(b,dead,true)
                b.vehicles[key]=nil
            end
            if obj(a) then pcall(function()a:K2_DestroyActor()end) end
            if not ok then once(b,"spawnError",tostring(result));return "SPAWN_FAIL" end
        end
        return result
    end
    live=function(c)
        if not obj(c.actor) or id(c.actor)~=c.key then return false end
        if get(c.actor,"bIsDestroyed")==true or get(c.actor,"bWrecked")==true then return false end
        local hc=read(function() return c.actor:GetArmourHealthComponent() end)
        if obj(hc) then
            if read(function() return hc:IsAlive()==false end,false) then return false end
            local h=get(hc,"HullHealth") or get(hc,"CurrentHealth")
            if type(h)=="number" and h<=0 then return false end
        end
        return true
    end
    local function countTeamTankCrew(b,team)
        if not b or not b.vehicles then return 0 end
        local total=0
        for _,v in pairs(b.vehicles) do
            if v and v.team==team and v.ai and live(v) then
                if v.crewMode==1 then
                    local humanSeats=0
                    local drv=get(v.actor,"DriverSeat")
                    local gun=get(v.actor,"GunnerSeat")
                    if obj(drv) and isAnyHumanPawn(b,get(drv,"CurrentOccupant")) then humanSeats=humanSeats+1 end
                    if obj(gun) and isAnyHumanPawn(b,get(gun,"CurrentOccupant")) then humanSeats=humanSeats+1 end
                    total=total+math.max(0,2-humanSeats)
                elseif v.crewMode==2 then
                    local humanInGun=false
                    local gun=get(v.actor,"GunnerSeat")
                    if obj(gun) and isAnyHumanPawn(b,get(gun,"CurrentOccupant")) then humanInGun=true end
                    if not humanInGun then total=total+1 end
                end
            end
        end
        return total
    end
    syncTeamBudgets=function(b,now)
        if not b or not b.opt then return end
        local fTeam,eTeam=b.side,3-b.side
        local repF,repE=0,0
        if (b.opt.LanEnabled==1 or b.opt.PvEServerMode==1) and b.opt.LanHumanReplacesBot==1 and b.lanRemoteHumansByTeam then
            repF=math.max(0,b.lanRemoteHumansByTeam[fTeam] or 0)
            repE=math.max(0,b.lanRemoteHumansByTeam[eTeam] or 0)
        end
        local wantInf={
            [fTeam]=math.max(0,b.opt.Friendly-repF-countTeamTankCrew(b,fTeam)),
            [eTeam]=math.max(0,b.opt.Enemy-repE-countTeamTankCrew(b,eTeam))
        }
        -- Tank Battle Mode: ZERO AI infantry bots (pure AI tank warfare only!)
        if isTankBattleMode(b) then
            wantInf[1]=0
            wantInf[2]=0
        end
        ensureSlots(b,wantInf[fTeam],wantInf[eTeam],now)
        local immediateTankBattle=isTankBattleMode(b)
        local toRetire={}
        local deferredByTeam={[1]=0,[2]=0}
        local function slotHumanDist(u)
            if not u.alive then return 1e9 end
            local p=u.pos or (obj(u.pawn) and loc(u.pawn) or nil)
            if not p or not b.here then return 1e9 end
            return dist(p,b.here)
        end
        for _,t in ipairs({fTeam,eTeam}) do
            local activeList,pendingList,disabledList={},{},{}
            for _,u in ipairs(b.slots) do
                if u.team==t then
                    if u.enabled and u.pendingRetire then
                        if not u.alive or immediateTankBattle then
                            u.pendingRetire=nil
                            toRetire[#toRetire+1]=u
                        else
                            pendingList[#pendingList+1]=u
                        end
                    elseif u.enabled then
                        activeList[#activeList+1]=u
                    else
                        disabledList[#disabledList+1]=u
                    end
                end
            end
            local want=wantInf[t]
            if #activeList<want then
                -- Budget grew (e.g. AI tank destroyed): un-mark pendingRetire slots first, then re-enable disabled slots!
                local need=want-#activeList
                table.sort(pendingList,function(a,c) return a.ord<c.ord end)
                for _,u in ipairs(pendingList) do
                    if need<=0 then break end
                    u.pendingRetire=nil
                    need=need-1
                end
                table.sort(disabledList,function(a,c) return a.ord<c.ord end)
                for _,u in ipairs(disabledList) do
                    if need<=0 then break end
                    u.enabled=true
                    u.pendingRetire=nil
                    u.nextLife=now
                    if u.phase=="retired" then u.phase="wait" end
                    need=need-1
                end
            elseif #activeList>want then
                -- Graceful BotShrink: retire dead/waiting slots FIRST, then live slots >120m from human (farthest first);
                -- any excess live bot within <=120m of human is marked pendingRetire (never pops in front of player!).
                local excess=#activeList-want
                local scored={}
                for _,u in ipairs(activeList) do
                    local dHum=slotHumanDist(u)
                    local prio=(not u.alive) and 0 or ((dHum>=12000 or immediateTankBattle) and 1 or 2)
                    scored[#scored+1]={u=u,prio=prio,dHum=dHum,ord=u.ord}
                end
                table.sort(scored,function(a,c)
                    if a.prio~=c.prio then return a.prio<c.prio end
                    if a.prio>=1 and math.abs(a.dHum-c.dHum)>200 then return a.dHum>c.dHum end
                    return a.ord>c.ord
                end)
                for i=1,excess do
                    local item=scored[i]
                    if item then
                        if item.prio<=1 or immediateTankBattle then
                            item.u.pendingRetire=nil
                            toRetire[#toRetire+1]=item.u
                        else
                            item.u.pendingRetire=true
                            deferredByTeam[t]=(deferredByTeam[t] or 0)+1
                        end
                    end
                end
            end
        end
        if #toRetire>0 then
            table.sort(toRetire,function(a,c) return a.ord>c.ord end)
            local retiredByTeam={[1]=0,[2]=0}
            for _,u in ipairs(toRetire) do
                retireSlotFull(b,u,now,true)
                retiredByTeam[u.team]=(retiredByTeam[u.team] or 0)+1
            end
            if obj(b.state) then pcall(compactDeadBots,b,b.state) end
            local rosterCount=obj(b.state) and read(function() return nitems(b.state.PlayerArray) end,-1) or -1
            for _,t in ipairs({fTeam,eTeam}) do
                if retiredByTeam[t]>0 or deferredByTeam[t]>0 then
                    botFixLog(("BotShrink team=%d want=%d retired=%d deferredNearHuman=%d roster=%d"):format(
                        t,wantInf[t],retiredByTeam[t],deferredByTeam[t],rosterCount))
                end
            end
        elseif deferredByTeam[fTeam]>0 or deferredByTeam[eTeam]>0 then
            for _,t in ipairs({fTeam,eTeam}) do
                if deferredByTeam[t]>0 then
                    botFixLog(("BotShrink team=%d want=%d retired=0 deferredNearHuman=%d (anti-vanish)"):format(
                        t,wantInf[t],deferredByTeam[t]))
                end
            end
        end
        local newTarget=wantInf[fTeam]+wantInf[eTeam]
        local sigBudget=wantInf[1]..":"..wantInf[2]
        if b.lastBudgetSig~=sigBudget then
            local grew=b.targetCount and newTarget>b.targetCount
            if b.lastBudgetSig~=nil then
                botFixLog(("BotBudget team1=%d team2=%d (Friendly=%d Enemy=%d)"):format(
                    wantInf[1],wantInf[2],b.opt.Friendly,b.opt.Enemy))
            end
            b.lastBudgetSig=sigBudget
            if grew then
                b.nextBirth=math.min(b.nextBirth or now,now)
                b.nextBirthWall=0
                b.nextWaveAt=0
            end
        end
        if b.targetCount~=newTarget then b.full=false end
        b.targetCount=newTarget
    end
    local function pollArmorRedeploy(b,now)
        if b.opt.TanksEnabled~=1 and not isTankBattleMode(b) and b.opt.SpgEnabled~=1 then return end
        local f=open("armor_redeploy.txt")
        if not f then return end
        local all=f:read("*a")
        f:close()
        if not all or all=="" then return end
        local reqs={}
        local seenSeq=b.seenRedeploySeq or 0
        for line in all:gmatch("[^\r\n]+") do
            local seqS,teamS,actorName,dxS,dyS,dzS,reason=line:match("^(%d+)|(%d+)|([^|]*)|([^|]+)|([^|]+)|([^|]+)|?(.*)$")
            local seq,team,dx,dy,dz=tonumber(seqS),tonumber(teamS),tonumber(dxS),tonumber(dyS),tonumber(dzS)
            if seq and team and dx and dy and dz and seq>seenSeq then
                reqs[#reqs+1]={seq=seq,team=team,actorName=actorName or "",dx=dx,dy=dy,dz=dz,reason=reason or ""}
            end
        end
        if #reqs==0 then return end
        table.sort(reqs,function(a,c) return a.seq<c.seq end)
        local didAny=false
        for _,rq in ipairs(reqs) do
            if rq.seq>(b.seenRedeploySeq or 0) then
                b.seenRedeploySeq=rq.seq
                local team=rq.team
                if (team==1 or team==2) and not isZombieTeam(b,team) then
                    local targetName=rq.actorName:lower():gsub("^%s+",""):gsub("%s+$","")
                    local reqIsSpg=(rq.reason:sub(1,4)=="spg_")
                    local defPos=v3(rq.dx,rq.dy,rq.dz)
                    local chosen=nil
                    if targetName~="" then
                        for _,c in pairs(b.vehicles) do
                            if c and live(c) then
                                local nm=read(function() return c.actor:GetName():lower() end) or short(c.actor):lower()
                                if nm==targetName then chosen=c;break end
                            end
                        end
                    end
                    if not chosen then
                        local farDist=reqIsSpg and 0 or 24000
                        for _,c in pairs(b.vehicles) do
                            if c and c.tank and ((c.isSpg==true)==reqIsSpg) and c.ai and c.team==team and c.pos and live(c) and not humanInTank(b,c) then
                                local d=dist(c.pos,defPos)
                                if d>farDist then farDist=d;chosen=c end
                            end
                        end
                    end
                    local chosenIsSpg=(chosen and chosen.isSpg==true) or reqIsSpg
                    local allowedNow=isTankBattleMode(b)
                        and (chosen==nil or isTbCategoryAllowed(b,tbVehicleCategory(chosen.keyName or chosen.name,chosen.isSpg,chosen.isRecon)))
                        or (chosenIsSpg and (b.opt.SpgEnabled==1) or (not chosenIsSpg and b.opt.TanksEnabled==1))
                    if allowedNow and chosen and live(chosen) then
                        if humanInTank(b,chosen) then
                            botFixLog(("ArmorRedeploy aborted: human in vehicle team=%d model=%s"):format(team,tostring(chosen.keyName or chosen.name)))
                        else
                            local oldModel=chosen.keyName or chosen.name
                            local isWedged=(rq.reason=="wedged_redeploy" or rq.reason=="spg_wedged")
                            local isRearStrag=(rq.reason=="rear_straggler" or rq.reason=="stranded" or rq.reason=="sector_fall")
                            local excl=(isWedged or isRearStrag) and chosen.pos or nil
                            local pos,yaw,srcTag
                            if chosen.isSpg then
                                pos,yaw,srcTag=spgFirePoint(b,chosen.team,defPos,oldModel,excl)
                            elseif isTankBattleMode(b) then
                                pos,yaw,srcTag=dispersedTankSpawnPoint(b,chosen.team,defPos,excl)
                            else
                                -- Round 4: Regular redeployed tanks ALWAYS prefer the frontline-closest active friendly rear GR first!
                                pos,yaw,srcTag=rearGarrisonTankPoint(b,chosen.team,defPos,excl,true)
                            end
                            local curGoalD=(chosen.pos and dist(chosen.pos,defPos)) or 999999
                            local newGoalD=(pos and dist(pos,defPos)) or 999999
                            local isSpgMove=(chosen.isSpg==true)
                            local baseCm=((b.opt and b.opt.TankSpawnDist) or 360)*100
                            local farCut=math.max(55000,baseCm+16000)
                            local nearCut=math.max(45000,baseCm+10000)
                            -- NEVER dump a wedged/SPG vehicle backward to distant HQ if HQ is farther than current position!
                            local badHqBackstep=(srcTag=="hq") and (newGoalD > curGoalD + 12000 or isSpgMove)
                            local rearGrAdvance=(not isSpgMove and srcTag=="reargr" and newGoalD < curGoalD - 2000)
                            local outOfBoundsNow=(chosen.pos~=nil) and (not isInsidePlayableMap(b,chosen.pos,1500))
                            if pos and yaw and (outOfBoundsNow or (not badHqBackstep and (isWedged or isSpgMove or rearGrAdvance or newGoalD < curGoalD - 4500 or (curGoalD > farCut and newGoalD < nearCut)))) then
                                local oldTeam=chosen.team
                                local oldCrewMode=chosen.crewMode or 1
                                local oldAuto=chosen.auto
                                local oldCounter=chosen.counterHeavy
                                local oldKey=chosen.key
                                local oldActor=chosen.actor
                                local oldSeats=chosen.seats
                                local fallbackMode=chosen.isSpg and "spgfire" or "armorfront"
                                retireTankCrew(b,chosen,true)
                                if oldSeats then for sk in pairs(oldSeats) do b.seats[sk]=nil end end
                                if oldKey then b.vehicles[oldKey]=nil end
                                if obj(oldActor) then pcall(function() oldActor:K2_DestroyActor() end) end
                                local res=spawn(b,now,oldModel,oldTeam,"xyz",pos,yaw,oldCrewMode,oldAuto,oldCounter)
                                if res:sub(1,2)~="OK" then
                                    res=spawn(b,now,oldModel,oldTeam,fallbackMode,nil,nil,oldCrewMode,oldAuto,oldCounter)
                                end
                                if res:sub(1,2)~="OK" then
                                    res=spawn(b,now,oldModel,oldTeam,"hq",nil,nil,oldCrewMode,oldAuto,oldCounter)
                                end
                                didAny=true
                                if res:sub(1,2)=="OK" then
                                    botFixLog(("ArmorRedeploy OK team=%d model=%s reason=%s src=%s -> (%.0f,%.0f,%.0f)"):format(
                                        oldTeam,tostring(oldModel),tostring(rq.reason),tostring(srcTag or "?"),pos.X,pos.Y,pos.Z))
                                else
                                    botFixLog(("ArmorRedeploy FAILED team=%d model=%s reason=%s src=%s res=%s"):format(
                                        oldTeam,tostring(oldModel),tostring(rq.reason),tostring(srcTag or "?"),tostring(res)))
                                end
                            elseif pos and yaw then
                                botFixLog(("ArmorRedeploy skipped (no closer spot) team=%d reason=%s src=%s cur=%.0fm cand=%.0fm"):format(
                                    team,tostring(rq.reason),tostring(srcTag or "?"),curGoalD*.01,newGoalD*.01))
                            end
                        end
                    end
                end
            end
        end
        if didAny then syncTeamBudgets(b,now) end
    end
    local function countLiveTanks(b)
        local tbOn=isTankBattleMode(b)
        local total,t1,t2=0,0,0
        for _,c in pairs(b.vehicles or {}) do
            local eligible=tbOn and (c and c.tank) or (c and c.tank and not c.isSpg and not c.isRecon)
            if eligible and live(c) and (c.ai or c.auto or c.counterHeavy or humanInTank(b,c)) then
                total=total+1
                if c.team==1 then t1=t1+1
                elseif c.team==2 then t2=t2+1 end
            end
        end
        return total,t1,t2
    end
    local function checkArmorBalance(b,now)
        local f=open("armor_balance.txt")
        if not f then return end
        local raw=f:read("*l")
        f:close()
        if not raw or raw=="" then return end
        local seq,teamS,reason,scoreS=raw:match("^(%d+)|(%d+)|([^|]+)|([^|]+)")
        if b.opt.TanksEnabled~=1 or b.opt.ArmorBalance~=1 then
            if seq then b.lastBalanceSeq=seq end
            write("armor_balance.txt","")
            return
        end
        local t=tonumber(teamS)
        if not seq or seq==b.lastBalanceSeq or (t~=1 and t~=2) or isZombieTeam(b,t) then
            write("armor_balance.txt","")
            return
        end
        b.lastBalanceSeq=seq
        write("armor_balance.txt","")
        -- Cap at max 1 active counter tank per side
        for _,c in pairs(b.vehicles) do
            if c.tank and c.team==t and c.counterHeavy and live(c) then
                botFixLog("ArmorBalance skipped: counter tank already active for team="..t)
                return
            end
        end
        -- Strictly enforce per-team and global live active-combat tank caps
        local totalLive,t1Live,t2Live=countLiveTanks(b)
        local teamLive=(t==1) and t1Live or t2Live
        local maxPerTeam=b.opt.MaxTanksPerTeam or 2
        local maxGlobal=b.opt.MaxTanksGlobal or 4
        if teamLive>=maxPerTeam or totalLive>=maxGlobal then
            botFixLog(("ArmorBalance skipped: cap team=%d (%d/%d) global=(%d/%d)"):format(
                t,teamLive,maxPerTeam,totalLive,maxGlobal))
            return
        end
        scanClasses(b,now)
        local chain,pickedTier=tankCandidatesFor(b,t,true)
        local spawnedName,result=nil,"NO_TIER_MODEL"
        for _,name in ipairs(chain) do
            if b.models[name] and b.models[name].family=="tank" then
                result=spawn(b,now,name,t,"armorfront",nil,nil,1,false,true)
                if result:sub(1,2)=="OK" then spawnedName=name;break end
            end
        end
        botFixLog(("ArmorBalance team=%d tier=%d(%s) reason=%s score=%s -> %s (%s)"):format(
            t,b.opt.TankTier or 0,tostring(pickedTier),tostring(reason),tostring(scoreS),tostring(spawnedName or "none"),tostring(result)))
    end
    local function launchFleet(b,now)
        if now<(b.fleetDue or 0) or not b.director then return end
        local tbOn=isTankBattleMode(b)
        b.fleetDue=now+(tbOn and 1.1 or 2.5)
        if not tbOn then
            guard(b,"armorBalance",checkArmorBalance,b,now)
        elseif b.tbTypesDirty then
            b.tbTypesDirty=nil
            local prune={}
            for k,c in pairs(b.vehicles or {}) do
                if c and c.tank and (c.ai or c.auto) and not humanInTank(b,c) and live(c) then
                    local cat=tbVehicleCategory(c.keyName or c.name,c.isSpg,c.isRecon)
                    if not isTbCategoryAllowed(b,cat) then
                        prune[#prune+1]={key=k,rec=c,cat=cat}
                    end
                end
            end
            for _,item in ipairs(prune) do
                cleanupTankOccupantsAndDestroy(b,item.rec.actor,item.rec,item.key,now)
                botFixLog(("[TANK-BATTLE-FLEET] Despawned unchecked category=%s model=%s team=%d"):format(
                    item.cat,tostring(item.rec.keyName or item.rec.name),item.rec.team or 0))
            end
        end
        local tbPlan=tbOn and readTankBattlePlan(b,now) or nil
        local totalLive,t1Live,t2Live=countLiveTanks(b)
        local teamLive={[1]=t1Live,[2]=t2Live}
        local tbMaxCap=(b.opt and b.opt.TankBattleMaxTanks) or 0
        local maxPerTeam=tbOn and ((tbMaxCap>0) and tbMaxCap or 999) or (b.opt.MaxTanksPerTeam or 2)
        local maxGlobal=tbOn and ((tbMaxCap>0) and (tbMaxCap*2) or 1998) or (b.opt.MaxTanksGlobal or 4)
        local startTeam=((b.fleetStartTeam or 0)%2)+1
        b.fleetStartTeam=startTeam
        local budgetDirty=false
        for stepIdx=0,1 do
            local t=((startTeam+stepIdx-1)%2)+1
            if isZombieTeam(b,t) then
                for k,c in pairs(b.vehicles) do
                    if c and c.team==t and live(c) then
                        cleanupTankOccupantsAndDestroy(b,c.actor,c,k,now)
                        budgetDirty=true
                    end
                end
            else
            local autoCount=0
            local hq=nearest(b,t)
            local teamBaseCfg=(t==1) and ((b.opt and b.opt.TankBattleBaseTanksTeam1) or (b.opt and b.opt.TankBattleBaseTanks) or 5)
                                      or ((b.opt and b.opt.TankBattleBaseTanksTeam2) or (b.opt and b.opt.TankBattleBaseTanks) or 5)
            local wantTeam=tbOn and math.min(maxPerTeam,tbPlan[t].target or teamBaseCfg) or b.opt.Armor
            local excessDespawn={}
            for k,c in pairs(b.vehicles) do
                if c.tank and not c.isSpg and c.team==t and c.pos and c.auto and c.ai and not c.counterHeavy and live(c) then
                    autoCount=autoCount+1
                    if not tbOn and autoCount>wantTeam then
                        if humanInTank(b,c) then
                            c.ai=false;c.auto=nil;c.crewMode=0
                            retireTankCrew(b,c,true)
                            budgetDirty=true
                        else
                            excessDespawn[#excessDespawn+1]={key=k,rec=c}
                        end
                    end
                end
            end
            for _,item in ipairs(excessDespawn) do
                cleanupTankOccupantsAndDestroy(b,item.rec.actor,item.rec,item.key,now)
                budgetDirty=true
            end
            -- In Tank Battle Mode: track per-death cooldown queue so 1 destroyed tank never blocks the rest of the army!
            local readyToSpawn=false
            if tbOn then
                b.tbDeadQueue=b.tbDeadQueue or {[1]={},[2]={}}
                local dq=b.tbDeadQueue[t]
                while #dq>0 and dq[1]<=now do table.remove(dq,1) end
                local pendingRespawns=#dq
                local effectiveSlots=teamLive[t]+pendingRespawns
                local allowImmediate=(effectiveSlots<wantTeam) or (tbPlan[t].surge and teamLive[t]<wantTeam)
                readyToSpawn=allowImmediate and (now>=(b["tbStagger"..t] or 0))
            else
                readyToSpawn=(autoCount<wantTeam) and (now>=(b["reinforce"..t] or 0))
            end
            if readyToSpawn and teamLive[t]<maxPerTeam and totalLive<maxGlobal and hq then
                scanClasses(b,now)
                local candidates,pickedTier
                if tbOn then
                    candidates,pickedTier=tankBattleCandidatesFor(b,t,tbPlan[t])
                else
                    candidates,pickedTier=tankCandidatesFor(b,t,false)
                end
                local spawnMode=tbOn and "tbdispersed" or "armorfront"
                local result,chosenName="NO_TIER_MODEL",nil
                for _,name in ipairs(candidates) do
                    local spec=b.models[name]
                    local okSpec=(tbOn or (ModHost and ModHost.hasConversion))
                        and (spec and (spec.family=="tank" or spec.family=="scout"))
                        or (spec and spec.family=="tank" and hasRotatingTurret(name))
                    if okSpec then
                        local useMode=(tbOn and isSpgModel(name)) and "spgfire" or spawnMode
                        result=spawn(b,now,name,t,useMode,nil,nil,1,true,false)
                        if result:sub(1,2)=="OK" then chosenName=name;break end
                        if result:sub(1,8)~="NO_CLASS" and result:sub(1,9)~="BAD_MODEL" then
                            result=spawn(b,now,name,t,"hq",nil,nil,1,true,false)
                            if result:sub(1,2)=="OK" then chosenName=name;break end
                            break -- site/collision blocked: do not spam identical retries across all remaining models this tick
                        end
                    end
                end
                if result:sub(1,2)=="OK" then
                    teamLive[t]=teamLive[t]+1
                    totalLive=totalLive+1
                    if tbOn then
                        local baseT=teamBaseCfg
                        local stag=(teamLive[t]<baseT) and 1.0 or (tbPlan[t].surge and 1.5 or 2.2)
                        b["tbStagger"..t]=now+stag
                        botFixLog(("[TANK-BATTLE-FLEET] team=%d spawned=%s tier=%s live=%d/%d global=%d/%d dom=%+.2f L/M/H=%d/%d/%d%% surge=%d"):format(
                            t,tostring(chosenName),tostring(pickedTier),teamLive[t],wantTeam,totalLive,maxGlobal,
                            tbPlan[t].dom or 0,tbPlan[t].L or 0,tbPlan[t].M or 0,tbPlan[t].H or 0,tbPlan[t].surge and 1 or 0))
                    else
                        b["reinforce"..t]=math.max(b["reinforce"..t] or 0,now+12)
                        note(("launchFleet team=%d tier=%d(%s) spawned=%s live=%d/%d global=%d/%d"):format(
                            t,b.opt.TankTier or 0,tostring(pickedTier),tostring(chosenName),
                            teamLive[t],maxPerTeam,totalLive,maxGlobal))
                    end
                else
                    if tbOn then
                        b["tbStagger"..t]=now+4.0
                    else
                        b["reinforce"..t]=math.max(b["reinforce"..t] or 0,now+16)
                    end
                    once(b,"armorFail"..t..result,"armor front "..t.." "..result)
                end
            end
            end
        end
        if budgetDirty then syncTeamBudgets(b,now) end
    end
    -- Rocket launchers ONLY (never PTRS-41 or Boys AT rifle!). Native rocket-launcher LoadoutID is selected
    -- directly via resolveAntiTankLoadoutId; supplyAtLauncher is only a lightweight fallback if a map/faction
    -- has no rocket-launcher loadout (never deletes or strips existing weapons).
    local function supplyAtLauncher(b,u,now)
        if b.opt and b.opt.ForbidAiAtWeapons==1 then return end
        if ModHost and ModHost.hasConversion then return end
        if isZombieTeam(b,u.team) then return end
        if not u.alive or not u.pos or u.roleName~="AntiTank" or not myBody(u) then return end
        if u.atTried==u.life then return end
        local p=u.pawn
        if not obj(p) or p:IsSeated() then return end
        u.atTried=u.life
        local slot,w=findItem(p,ROCKET_LAUNCHER_TOKENS)
        if slot and obj(w) then
            once(b,"atHas"..u.team,"AT rocket launcher present team="..u.team.." kit="..tostring(u.loadoutId or 0).." slot="..tostring(slot).." "..short(w))
            return
        end
        scanClasses(b,now)
        local army=faction(b,u.team)
        local list=({
            GER={"PanzerSchreck_V2","PanzerSchreck","Bazooka_V2"},
            US={"Bazooka_V2","Bazooka"},
            RU={"Bazooka_V2","Bazooka","PanzerSchreck_V2"},
            COM={"PIAT","Bazooka_V2","Bazooka"}
        })[army] or {"Bazooka_V2","PanzerSchreck_V2","PIAT"}
        local okS,newW,newSlot=supply(b,p,list,nil)
        if okS and obj(newW) then
            if not b["atSuppliedLog"..u.team] then
                b["atSuppliedLog"..u.team]=true
                botFixLog(("AT rocket launcher supplied team=%d army=%s slot=%s %s"):format(u.team,tostring(army),tostring(newSlot),short(newW)))
            end
        else
            local s2,w2=findItem(p,ROCKET_LAUNCHER_TOKENS)
            if s2 and obj(w2) then once(b,"atHas"..u.team,"AT rocket launcher present team="..u.team.." slot="..tostring(s2).." "..short(w2))
            else once(b,"noLauncher"..u.team,"AT rocket launcher unavailable for team "..u.team) end
        end
    end
    local TANK_SEAT_KEYS={"DriverSeat","GunnerSeat","CommanderSeat","LoaderSeat","FrontPassengerSeat"}
    local function isTankActor(b,a,c)
        if not obj(a) then return false end
        if c and c.tank then return true end
        local nm=model(a)
        local spec=b.models and b.models[nm]
        if spec then
            return spec.family=="tank" or spec.family=="scout"
        end
        return kind(a,"/Script/HLL.BaseTank")
    end
    local function humanInActor(b,a,c)
        if not obj(a) or not obj(b.pc) then return false,nil end
        local p=read(function() return b.pc:K2_GetPawn() end)
        if not obj(p) then return false,nil end
        local curSeat=read(function() return p:GetCurrentSeat() end)
        if obj(curSeat) and read(function() return same(curSeat:GetSeatOwner(),a) end,false) then
            return true,curSeat
        end
        if same(a,p) then return true,curSeat end
        if c and c.seats then
            for _,s in pairs(c.seats) do
                if obj(s) and (same(s,p) or same(get(s,"CurrentOccupant"),p)) then return true,s end
            end
        end
        for _,sk in ipairs(TANK_SEAT_KEYS) do
            local s=get(a,sk)
            if obj(s) and (same(s,p) or same(get(s,"CurrentOccupant"),p)) then return true,s end
        end
        return false,nil
    end
    local function cleanupTankOccupantsAndDestroy(b,a,c,k,now)
        if c then
            retireTankCrew(b,c,true)
            if c.seats then for sk in pairs(c.seats) do b.seats[sk]=nil end end
        end
        local humanPawn=obj(b.pc) and read(function() return b.pc:K2_GetPawn() end) or nil
        if obj(a) then
            for _,sk in ipairs(TANK_SEAT_KEYS) do
                local s=get(a,sk)
                if obj(s) then
                    local occ=get(s,"CurrentOccupant")
                    if obj(occ) and not (obj(humanPawn) and same(occ,humanPawn)) and kind(occ,"/Script/HLL.ShooterBot") then
                        local occId=id(occ)
                        local matchedSlot=false
                        for _,u in ipairs(b.slots or {}) do
                            if u.body and u.body==occId then
                                pcall(fallen,b,u,b.state,now)
                                matchedSlot=true;break
                            end
                        end
                        if not matchedSlot then
                            local ctrl=read(function() return occ:GetController() end)
                            if obj(ctrl) and kind(ctrl,"/Script/HLL.ShooterAIController") and not kind(ctrl,"/Script/Engine.PlayerController") then
                                pcall(function() ctrl:UnPossess() end)
                            end
                            pcall(function() occ:SetActorHiddenInGame(true); occ:SetActorEnableCollision(false) end)
                            pcall(function() occ:K2_DestroyActor() end)
                        end
                    end
                    local seatId=id(s)
                    if seatId and b.seats then b.seats[seatId]=nil end
                end
            end
            pcall(function() a:SetActorHiddenInGame(true) end)
            pcall(function() a:SetActorEnableCollision(false) end)
            pcall(function() a:K2_DestroyActor() end)
        end
        if k then
            if b.vehicles then b.vehicles[k]=nil end
            if b.deadWrecks then b.deadWrecks[k]=nil end
        end
    end
    local function processPendingClearTanks(b,now)
        local pending=b.pendingClearTanks
        if not pending or not next(pending) then return end
        local anyDestroyed=false
        for k,item in pairs(pending) do
            if not obj(item.actor) or (item.key and id(item.actor)~=item.key) then
                pending[k]=nil
            else
                local stillIn,curSeat=humanInActor(b,item.actor,item.rec)
                if not stillIn then
                    if not item.exitedAt then
                        item.exitedAt=now
                    elseif now>=item.exitedAt+0.15 then
                        cleanupTankOccupantsAndDestroy(b,item.actor,item.rec,item.key,now)
                        pending[k]=nil
                        anyDestroyed=true
                        botFixLog(("clear_tanks: deferred human tank destroyed cleanly (%s)"):format(tostring(item.name)))
                    end
                elseif now>=(item.maxWait or 0) then
                    pending[k]=nil
                    pcall(registerCar,b,item.actor)
                    botFixLog(("clear_tanks: aborted destroying tank %s (human exit timed out safely)"):format(tostring(item.name)))
                elseif now>=(item.lastTryAt or 0)+0.45 then
                    item.lastTryAt=now
                    local s=obj(curSeat) and curSeat or item.seat
                    if obj(s) then pcall(function() s:Server_TryExit() end) end
                end
            end
        end
        if anyDestroyed then
            b.auditDue=0
            write("clear_tanks.flag",tostring(os.time()).."\n")
            syncTeamBudgets(b,now)
        end
    end
    local function clearAllTanks(b,now)
        initStaticWrecks(b)
        local targets,seen={},{}
        local function addTarget(a,c)
            if not obj(a) or not sameWorld(b,a) then return end
            local k=id(a)
            if not k or seen[k] then return end
            if not isTankActor(b,a,c) then return end
            seen[k]=true
            targets[#targets+1]={actor=a,rec=c or (b.vehicles and b.vehicles[k]),key=k,name=(c and (c.keyName or c.name)) or model(a)}
        end
        for _,c in pairs(b.vehicles or {}) do
            if c and obj(c.actor) then addTarget(c.actor,c) end
        end
        for _,clsName in ipairs({"BaseTank","BaseVehicle","HLLVehicle"}) do
            for _,a in ipairs(all(clsName)) do
                if obj(a) then addTarget(a,b.vehicles and b.vehicles[id(a)]) end
            end
        end
        local cleared,deferred=0,0
        b.pendingClearTanks=b.pendingClearTanks or {}
        for _,t in ipairs(targets) do
            local inTank,curSeat=humanInActor(b,t.actor,t.rec)
            if inTank then
                -- Never destroy a tank while the human is seated inside: retire AI crew, trigger safe native exit,
                -- and destroy cleanly once the human finishes unseating (+0.15s fade handoff grace).
                if t.rec then
                    t.rec.ai=false;t.rec.auto=nil;t.rec.counterHeavy=nil;t.rec.crewMode=0
                    retireTankCrew(b,t.rec,true)
                    if t.rec.seats then for sk in pairs(t.rec.seats) do b.seats[sk]=nil end end
                end
                if b.vehicles and t.key then b.vehicles[t.key]=nil end
                if obj(curSeat) then
                    local et=get(curSeat,"ExitTime")
                    if type(et)=="number" and et>0.15 then set(curSeat,"ExitTime",0.15) end
                    pcall(function() curSeat:Server_TryExit() end)
                end
                b.pendingClearTanks[t.key]={actor=t.actor,key=t.key,rec=t.rec,name=t.name,seat=curSeat,
                    queuedAt=now,lastTryAt=now,maxWait=now+2.5}
                deferred=deferred+1
                cleared=cleared+1
            else
                cleanupTankOccupantsAndDestroy(b,t.actor,t.rec,t.key,now)
                cleared=cleared+1
            end
        end
        local wrecks=sweepWrecksNear(b,nil)
        local resumeDelay=math.min(10,b.opt.TankRespawnSec or 120)
        b.reinforce1=now+resumeDelay
        b.reinforce2=now+resumeDelay
        b.spgReinforce1=now+resumeDelay
        b.spgReinforce2=now+resumeDelay
        b.fleetDue=now+math.min(5,resumeDelay)
        b.spgDue=now+math.min(5,resumeDelay)
        b.tbDeadQueue={[1]={},[2]={}}
        b.tbStagger1=now+3;b.tbStagger2=now+3
        b.lastTankSpawns={}
        b.lastBalanceSeq=nil
        b.auditDue=0
        write("armor_balance.txt","")
        write("armor_redeploy.txt","")
        write("tank_battle_plan.txt","")
        write("clear_tanks.flag",tostring(os.time()).."\n")
        syncTeamBudgets(b,now)
        botFixLog(("clear_tanks: cleared=%d (immediate=%d deferredHuman=%d) wrecks=%d nextAutoSpawn=%ds (TanksEnabled=%d SpgEnabled=%d Armor=%d ArmorBalance=%d)"):format(
            cleared,cleared-deferred,deferred,wrecks,resumeDelay,b.opt.TanksEnabled or 0,b.opt.SpgEnabled or 0,b.opt.Armor or 0,b.opt.ArmorBalance or 0))
        return ("CLEARED %d"):format(cleared)
    end
    local function maintainSpgFleet(b,now)
        if not b.opt then return end
        if isTankBattleMode(b) then
            -- Tank Battle Mode owns all SPG spawns strictly via TankBattleAllowSpg (unchecked = 0 SPGs!)
            if b.opt.TankBattleAllowSpg==0 then
                local toDespawn={}
                for k,c in pairs(b.vehicles or {}) do
                    if c and c.isSpg and (c.ai or c.auto) and not humanInTank(b,c) and live(c) then
                        toDespawn[#toDespawn+1]={key=k,rec=c}
                    end
                end
                for _,item in ipairs(toDespawn) do
                    cleanupTankOccupantsAndDestroy(b,item.rec.actor,item.rec,item.key,now)
                end
            end
            return
        end
        local budgetDirty=false
        if b.opt.SpgEnabled~=1 then
            if not b.spgDisabledLogged then
                b.spgDisabledLogged=true
                botFixLog("SpgEnabled=0 -> disabling AI SPG spawns & cleaning up existing AI SPGs")
            end
            local toDespawn={}
            for k,c in pairs(b.vehicles or {}) do
                if c and c.isSpg and (c.ai or c.auto) and live(c) then
                    if humanInTank(b,c) then
                        -- Never despawn a human-occupied SPG; only retire its AI crew
                        c.ai=false;c.auto=nil;c.crewMode=0
                        retireTankCrew(b,c,true)
                        budgetDirty=true
                        botFixLog(("SpgEnabled=0: retired AI crew from human-occupied SPG %s team=%d"):format(tostring(c.name or c.keyName),c.team or 0))
                    else
                        toDespawn[#toDespawn+1]={key=k,rec=c}
                    end
                end
            end
            for _,item in ipairs(toDespawn) do
                local c=item.rec
                cleanupTankOccupantsAndDestroy(b,c.actor,c,item.key,now)
                budgetDirty=true
                botFixLog(("SpgEnabled=0: despawned AI SPG %s team=%d"):format(tostring(c.name or c.keyName),c.team or 0))
            end
            if budgetDirty then syncTeamBudgets(b,now) end
            return
        end
        if b.spgDisabledLogged then
            b.spgDisabledLogged=nil
            b.spgDue=0
            botFixLog("SpgEnabled=1 -> resumed AI SPG director (max 1/faction, excluded from tank caps)")
        end
        if now<(b.spgDue or 0) or not b.director then return end
        b.spgDue=now+2.5
        local startTeam=((b.spgStartTeam or 0)%2)+1
        b.spgStartTeam=startTeam
        for stepIdx=0,1 do
            local t=((startTeam+stepIdx-1)%2)+1
            if isZombieTeam(b,t) then
                for k,c in pairs(b.vehicles or {}) do
                    if c and c.isSpg and c.team==t and live(c) then
                        cleanupTankOccupantsAndDestroy(b,c.actor,c,k,now)
                        budgetDirty=true
                    end
                end
            else
            local nonAutoCount=0
            local autoList={}
            for k,c in pairs(b.vehicles or {}) do
                if c and c.isSpg and c.team==t and live(c) and (c.ai or c.auto or humanInTank(b,c)) then
                    if c.auto and c.ai and not humanInTank(b,c) then
                        autoList[#autoList+1]={key=k,rec=c}
                    else
                        nonAutoCount=nonAutoCount+1
                    end
                end
            end
            local keepAuto=math.max(0,1-nonAutoCount)
            if #autoList>keepAuto then
                table.sort(autoList,function(a,c)
                    return (a.rec.start or 0)<(c.rec.start or 0)
                end)
                for i=keepAuto+1,#autoList do
                    local item=autoList[i]
                    local c=item.rec
                    cleanupTankOccupantsAndDestroy(b,c.actor,c,item.key,now)
                    budgetDirty=true
                    botFixLog(("SpgDirector: despawned excess AI SPG %s team=%d (max 1/faction)"):format(tostring(c.name or c.keyName),t))
                end
            end
            local activeCount=nonAutoCount+math.min(#autoList,keepAuto)
            local hq=nearest(b,t)
            if activeCount==0 and hq and now>=(b["spgReinforce"..t] or 0) then
                scanClasses(b,now)
                local candidates=spgCandidatesFor(b,t)
                local result,chosenName="NO_SPG_MODEL",nil
                for _,name in ipairs(candidates) do
                    local spec=b.models[name]
                    if spec and spec.family=="tank" then
                        result=spawn(b,now,name,t,"spgfire",nil,nil,1,true,false)
                        if result:sub(1,2)=="OK" then chosenName=name;break end
                        if result:sub(1,8)~="NO_CLASS" and result:sub(1,9)~="BAD_MODEL" then
                            result=spawn(b,now,name,t,"hq",nil,nil,1,true,false)
                            if result:sub(1,2)=="OK" then chosenName=name;break end
                            break -- site/collision blocked: do not spam identical retries across all remaining models this tick
                        end
                    end
                end
                if result:sub(1,2)=="OK" then
                    b["spgReinforce"..t]=math.max(b["spgReinforce"..t] or 0,now+15)
                    botFixLog(("SpgDirector team=%d spawned=%s (max 1/faction, excluded from tank caps)"):format(
                        t,tostring(chosenName)))
                else
                    b["spgReinforce"..t]=math.max(b["spgReinforce"..t] or 0,now+18)
                    once(b,"spgFail"..t..result,"spg spawn "..t.." "..result)
                end
            end
            end
        end
        if budgetDirty then syncTeamBudgets(b,now) end
    end
    local function armor(b,now)
        if not b or not b.opt or not b.vehicles then return end
        initStaticWrecks(b)
        guard(b,"pendingClearTanks",processPendingClearTanks,b,now)
        guard(b,"dynamicWrecks",manageDynamicWrecks,b,now)
        local tankChanged=false
        if now>=(b.sampleCars or 0) then
            b.sampleCars=now+.2
            for k,c in pairs(b.vehicles) do
                if live(c) then
                    c.pos=loc(c.actor)
                    if (c.created or c.ai or c.emptyOnly) and not c.inactivityDisabled then
                        disableInactivity(c.actor)
                        c.inactivityDisabled=true
                    end
                else
                    local hadAiCrew=c.ai and (c.crewMode==1 or c.crewMode==2)
                    if c.isSpg then
                        if c.auto then
                            local cd=b.opt.TankRespawnSec or 120
                            b["spgReinforce"..c.team]=math.max(b["spgReinforce"..c.team] or 0,now+cd)
                            note(("spg destroyed team=%d model=%s -> spgReinforce cooldown %ds"):format(
                                c.team,tostring(c.name or c.keyName),cd))
                        end
                    elseif c.auto or c.counterHeavy then
                        if isTankBattleMode(b) then
                            local tbPlan=readTankBattlePlan(b,now)
                            local cd=(tbPlan and tbPlan[c.team] and tbPlan[c.team].cd) or 18
                            b.tbDeadQueue=b.tbDeadQueue or {[1]={},[2]={}}
                            local dq=b.tbDeadQueue[c.team]
                            dq[#dq+1]=now+cd
                            table.sort(dq)
                            botFixLog(("[TANK-BATTLE-LOSS] team=%d model=%s destroyed -> replacement queued in %.0fs"):format(
                                c.team,tostring(c.name or c.keyName),cd))
                        else
                            local cd=b.opt.TankRespawnSec or 120
                            b["reinforce"..c.team]=math.max(b["reinforce"..c.team] or 0,now+cd)
                            note(("tank destroyed team=%d model=%s -> reinforce cooldown %ds"):format(
                                c.team,tostring(c.name or c.keyName),cd))
                        end
                    end
                    if c.seats then for sk in pairs(c.seats) do b.seats[sk]=nil end end
                    retireTankCrew(b,c,true)
                    if obj(c.actor) then
                        b.deadWrecks=b.deadWrecks or {}
                        local wKey=id(c.actor) or c.key
                        if wKey and not b.deadWrecks[wKey] then
                            local wreckDelay=isTankBattleMode(b) and 2.2 or 5.5
                            b.deadWrecks[wKey]={actor=c.actor,key=wKey,pos=loc(c.actor) or c.pos,destroyAt=now+wreckDelay,name=c.name}
                        end
                    end
                    b.vehicles[k]=nil
                    if hadAiCrew then tankChanged=true end
                end
            end
            if b.deadWrecks then
                for wk,w in pairs(b.deadWrecks) do
                    if not obj(w.actor) or (w.key and id(w.actor)~=w.key) then
                        b.deadWrecks[wk]=nil
                    elseif now>=(w.destroyAt or 0) then
                        local okD=destroyDynamicWreck(w.actor)
                        note(("destroyed dead tank wreck %s ok=%s"):format(tostring(w.name or wk),tostring(okD)))
                        b.deadWrecks[wk]=nil
                    end
                end
            end
        end
        if tankChanged then syncTeamBudgets(b,now) end
        guard(b,"hqVehSync",syncPrePlacedFactionVehicles,b,now)
        guard(b,"soloTankSeat",tickSoloTankAutoCommanderSeat,b,now)
        if not b or not b.opt then return end
        if b.opt.TanksEnabled==1 or isTankBattleMode(b) or b.opt.SpgEnabled==1 then
            if now>=(b.redeployPollAt or 0) then
                b.redeployPollAt=now+.5
                guard(b,"armorRedeploy",pollArmorRedeploy,b,now)
            end
        end
        if b.opt.TanksEnabled==1 or isTankBattleMode(b) then
            if b.tanksDisabledLogged then
                b.tanksDisabledLogged=nil
                botFixLog("TanksEnabled=1 -> resumed AI tank spawns & crew")
            end
            guard(b,"fleet",launchFleet,b,now)
            for _,c in pairs(b.vehicles) do
                if not c.isSpg and c.ai and (c.crewMode==1 or c.crewMode==2) and c.pos and obj(c.actor) then
                    guard(b,"tank crew",maintainTankCrew,b,c,now)
                end
            end
        elseif not b.tanksDisabledLogged then
            b.tanksDisabledLogged=true
            botFixLog("TanksEnabled=0 -> paused AI tank spawns, ArmorBalance & AI crew injection")
        end
        guard(b,"spgFleet",maintainSpgFleet,b,now)
        if b.opt.SpgEnabled==1 then
            for _,c in pairs(b.vehicles) do
                if c.isSpg and c.ai and (c.crewMode==1 or c.crewMode==2) and c.pos and obj(c.actor) then
                    guard(b,"spg crew",maintainTankCrew,b,c,now)
                end
            end
        end
        if now>=(b.atCheck or 0) then
            b.atCheck=now+1.2
            for _,u in ipairs(b.slots) do
                if u.roleName=="AntiTank" then guard(b,"AT supply",supplyAtLauncher,b,u,now) end
            end
        end
    end
    -- =========================================================================
    -- Dual-Engine Dynamic Weather Director:
    --   Engine A: Native HLL AHLLWeatherManagerActor / AWeatherManager (where present)
    --   Engine B: Universal UE4 DirectionalLight + SkyLight + ExponentialHeightFog +
    --             WindDirectionalSource + UHLLWeatherVFXComponent / lightning flashes
    --             + live weather_vis.txt AI sight-range synchronization (works on ALL maps!)
    -- =========================================================================
    local function lerp(a,b,t) return a+(b-a)*t end
    local function lerpColor(c1,c2,t)
        return {R=lerp(c1.R,c2.R,t),G=lerp(c1.G,c2.G,t),B=lerp(c1.B,c2.B,t),A=1.0}
    end
    local function weatherPresetsForClimate(clim,mode)
        if clim=="winter" then
            if mode==2 then
                return {
                    {name="overcast", sunM=0.58, skyM=0.80, fogM=2.2, fogMin=0.012, startM=0.45, windM=1.6, tint={R=0.78,G=0.84,B=0.92}, vis=0.82, vfx=1, lightning=false},
                    {name="snow",     sunM=0.42, skyM=0.72, fogM=3.6, fogMin=0.024, startM=0.25, windM=2.2, tint={R=0.80,G=0.86,B=0.95}, vis=0.70, vfx=2, lightning=false},
                    {name="blizzard", sunM=0.28, skyM=0.62, fogM=5.8, fogMin=0.042, startM=0.12, windM=3.2, tint={R=0.76,G=0.83,B=0.93}, vis=0.56, vfx=4, lightning=false},
                    {name="fog",      sunM=0.48, skyM=0.76, fogM=4.6, fogMin=0.032, startM=0.18, windM=1.2, tint={R=0.82,G=0.87,B=0.94}, vis=0.62, vfx=1, lightning=false},
                }
            elseif mode==3 then
                return {
                    {name="clear",    sunM=1.00, skyM=1.00, fogM=1.0, fogMin=0.002, startM=1.00, windM=1.0, tint={R=0.92,G=0.95,B=1.00}, vis=1.00, vfx=0, lightning=false},
                    {name="fog",      sunM=0.62, skyM=0.84, fogM=3.8, fogMin=0.024, startM=0.22, windM=1.1, tint={R=0.82,G=0.87,B=0.94}, vis=0.68, vfx=1, lightning=false},
                    {name="heavyfog", sunM=0.44, skyM=0.74, fogM=6.2, fogMin=0.045, startM=0.10, windM=1.3, tint={R=0.78,G=0.84,B=0.92}, vis=0.55, vfx=1, lightning=false},
                }
            end
            return {
                {name="clear",    sunM=1.00, skyM=1.00, fogM=1.0, fogMin=0.002, startM=1.00, windM=1.0, tint={R=0.94,G=0.96,B=1.00}, vis=1.00, vfx=0, lightning=false},
                {name="overcast", sunM=0.64, skyM=0.84, fogM=1.9, fogMin=0.010, startM=0.55, windM=1.4, tint={R=0.82,G=0.87,B=0.94}, vis=0.88, vfx=1, lightning=false},
                {name="snow",     sunM=0.46, skyM=0.74, fogM=3.4, fogMin=0.022, startM=0.28, windM=2.0, tint={R=0.80,G=0.86,B=0.95}, vis=0.72, vfx=2, lightning=false},
                {name="blizzard", sunM=0.32, skyM=0.66, fogM=5.2, fogMin=0.036, startM=0.15, windM=2.9, tint={R=0.76,G=0.83,B=0.93}, vis=0.58, vfx=3, lightning=false},
            }
        elseif clim=="desert" then
            if mode==2 then
                return {
                    {name="haze",      sunM=0.76, skyM=0.88, fogM=2.4, fogMin=0.014, startM=0.42, windM=1.8, tint={R=0.92,G=0.80,B=0.62}, vis=0.80, vfx=1, lightning=false},
                    {name="dustwind",  sunM=0.58, skyM=0.78, fogM=4.2, fogMin=0.028, startM=0.22, windM=2.6, tint={R=0.88,G=0.73,B=0.52}, vis=0.66, vfx=2, lightning=false},
                    {name="sandstorm", sunM=0.38, skyM=0.66, fogM=6.8, fogMin=0.048, startM=0.10, windM=3.5, tint={R=0.84,G=0.66,B=0.44}, vis=0.54, vfx=4, lightning=false},
                }
            elseif mode==3 then
                return {
                    {name="clear",     sunM=1.00, skyM=1.00, fogM=1.0, fogMin=0.002, startM=1.00, windM=1.0, tint={R=1.00,G=0.95,B=0.85}, vis=1.00, vfx=0, lightning=false},
                    {name="haze",      sunM=0.72, skyM=0.86, fogM=3.5, fogMin=0.022, startM=0.25, windM=1.6, tint={R=0.90,G=0.78,B=0.58}, vis=0.68, vfx=1, lightning=false},
                    {name="sandstorm", sunM=0.46, skyM=0.70, fogM=6.0, fogMin=0.042, startM=0.12, windM=2.8, tint={R=0.85,G=0.68,B=0.46}, vis=0.56, vfx=3, lightning=false},
                }
            end
            return {
                {name="clear",     sunM=1.00, skyM=1.00, fogM=1.0, fogMin=0.002, startM=1.00, windM=1.0, tint={R=1.00,G=0.95,B=0.86}, vis=1.00, vfx=0, lightning=false},
                {name="haze",      sunM=0.78, skyM=0.88, fogM=2.2, fogMin=0.012, startM=0.45, windM=1.7, tint={R=0.92,G=0.80,B=0.62}, vis=0.84, vfx=1, lightning=false},
                {name="sandstorm", sunM=0.42, skyM=0.68, fogM=5.8, fogMin=0.040, startM=0.12, windM=3.1, tint={R=0.84,G=0.66,B=0.45}, vis=0.56, vfx=3, lightning=false},
            }
        else
            if mode==2 then
                return {
                    {name="overcast", sunM=0.56, skyM=0.78, fogM=2.0, fogMin=0.010, startM=0.50, windM=1.6, tint={R=0.70,G=0.75,B=0.82}, vis=0.85, vfx=1, lightning=false},
                    {name="rain",     sunM=0.42, skyM=0.68, fogM=3.2, fogMin=0.018, startM=0.30, windM=2.3, tint={R=0.62,G=0.68,B=0.76}, vis=0.74, vfx=2, lightning=false},
                    {name="storm",    sunM=0.28, skyM=0.56, fogM=4.6, fogMin=0.030, startM=0.18, windM=3.2, tint={R=0.52,G=0.58,B=0.68}, vis=0.60, vfx=4, lightning=true},
                    {name="fog",      sunM=0.52, skyM=0.76, fogM=4.8, fogMin=0.032, startM=0.16, windM=1.2, tint={R=0.76,G=0.80,B=0.84}, vis=0.60, vfx=1, lightning=false},
                }
            elseif mode==3 then
                return {
                    {name="clear",    sunM=1.00, skyM=1.00, fogM=1.0, fogMin=0.002, startM=1.00, windM=1.0, tint={R=0.96,G=0.96,B=0.94}, vis=1.00, vfx=0, lightning=false},
                    {name="fog",      sunM=0.66, skyM=0.84, fogM=3.6, fogMin=0.022, startM=0.24, windM=1.1, tint={R=0.78,G=0.82,B=0.85}, vis=0.68, vfx=0, lightning=false},
                    {name="heavyfog", sunM=0.46, skyM=0.72, fogM=6.2, fogMin=0.044, startM=0.10, windM=1.2, tint={R=0.74,G=0.78,B=0.82}, vis=0.55, vfx=0, lightning=false},
                }
            end
            return {
                {name="clear",    sunM=1.00, skyM=1.00, fogM=1.0, fogMin=0.002, startM=1.00, windM=1.0, tint={R=0.98,G=0.97,B=0.95}, vis=1.00, vfx=0, lightning=false},
                {name="overcast", sunM=0.62, skyM=0.82, fogM=1.8, fogMin=0.009, startM=0.55, windM=1.5, tint={R=0.72,G=0.77,B=0.83}, vis=0.88, vfx=1, lightning=false},
                {name="fog",      sunM=0.54, skyM=0.78, fogM=4.2, fogMin=0.028, startM=0.20, windM=1.2, tint={R=0.78,G=0.82,B=0.85}, vis=0.64, vfx=1, lightning=false},
                {name="rain",     sunM=0.44, skyM=0.70, fogM=3.0, fogMin=0.017, startM=0.32, windM=2.2, tint={R=0.64,G=0.70,B=0.78}, vis=0.76, vfx=2, lightning=false},
                {name="storm",    sunM=0.30, skyM=0.58, fogM=4.4, fogMin=0.028, startM=0.18, windM=3.0, tint={R=0.54,G=0.60,B=0.70}, vis=0.62, vfx=3, lightning=true},
            }
        end
    end
    local function snapshotWeatherBaseline(b)
        local dw=b.dynWeather
        if dw.baselined then return end
        dw.baselined=true
        dw.suns={};dw.skies={};dw.fogs={};dw.winds={};dw.nativeMgr=nil
        pcall(function()
            for _,wmCls in ipairs({"HLLWeatherManagerActor","WeatherManager","WeatherManagerActor"}) do
                if dw.nativeMgr then break end
                for _,wm in ipairs(FindAllOf(wmCls) or {}) do
                    if liveObj(b,wm) then dw.nativeMgr=wm; break end
                end
            end
            for _,dl in ipairs(FindAllOf("DirectionalLight") or {}) do
                if liveObj(b,dl) and obj(dl.LightComponent) then
                    local lc=dl.LightComponent
                    local col=read(function() return lc.LightColor end)
                    dw.suns[#dw.suns+1]={
                        comp=lc,
                        intensity=read(function() return lc.Intensity end,3.0) or 3.0,
                        color=(col and col.R) and {R=col.R/255,G=col.G/255,B=col.B/255,A=1} or {R=1,G=0.96,B=0.90,A=1},
                    }
                end
            end
            for _,sl in ipairs(FindAllOf("SkyLight") or {}) do
                if liveObj(b,sl) and obj(sl.LightComponent) then
                    local lc=sl.LightComponent
                    local col=read(function() return lc.LightColor end)
                    dw.skies[#dw.skies+1]={
                        comp=lc,
                        intensity=read(function() return lc.Intensity end,1.0) or 1.0,
                        color=(col and col.R) and {R=col.R/255,G=col.G/255,B=col.B/255,A=1} or {R=0.85,G=0.90,B=1.0,A=1},
                    }
                end
            end
            for _,fg in ipairs(FindAllOf("ExponentialHeightFog") or {}) do
                if liveObj(b,fg) and obj(fg.Component) then
                    local fc=fg.Component
                    local col=read(function() return fc.FogInscatteringColor end)
                    dw.fogs[#dw.fogs+1]={
                        comp=fc,
                        density=read(function() return fc.FogDensity end,0.005) or 0.005,
                        startDist=read(function() return fc.StartDistance end,2500) or 2500,
                        color=(col and col.R) and {R=col.R,G=col.G,B=col.B,A=1} or {R=0.75,G=0.80,B=0.86,A=1},
                    }
                end
            end
            for _,wd in ipairs(FindAllOf("WindDirectionalSource") or {}) do
                if liveObj(b,wd) and obj(wd.Component) then
                    local wc=wd.Component
                    dw.winds[#dw.winds+1]={
                        comp=wc,
                        speed=read(function() return wc.Speed end,0.15) or 0.15,
                        strength=read(function() return wc.Strength end,0.15) or 0.15,
                    }
                end
            end
        end)
        botFixLog(("DynamicWeather baseline: suns=%d skies=%d fogs=%d winds=%d nativeMgr=%s climate=%s"):format(
            #dw.suns,#dw.skies,#dw.fogs,#dw.winds,tostring(dw.nativeMgr~=nil),tostring(dw.climate)))
    end
    local function applyWeatherBlend(b,dw,cur,flashBoost)
        local function wCall(tag,fn)
            local ok,err=pcall(fn)
            if not ok and not dw.errLogged then
                dw.errLogged=true
                botFixLog("DynamicWeather call warn ["..tag.."]: "..tostring(err))
            end
        end
        local flash=flashBoost or 0
        for _,s in ipairs(dw.suns) do
            if obj(s.comp) then
                wCall("sun.int",function() s.comp:SetIntensity(math.max(0.05,s.intensity*cur.sunM+flash*4.5)) end)
                wCall("sun.col",function()
                    s.comp:SetLightColor({
                        R=math.min(1,s.color.R*cur.tint.R+flash*0.35),
                        G=math.min(1,s.color.G*cur.tint.G+flash*0.38),
                        B=math.min(1,s.color.B*cur.tint.B+flash*0.45),
                        A=1.0
                    },true)
                end)
            end
        end
        for _,sk in ipairs(dw.skies) do
            if obj(sk.comp) then
                wCall("sky.int",function() sk.comp:SetIntensity(math.max(0.05,sk.intensity*cur.skyM+flash*2.2)) end)
                wCall("sky.col",function()
                    sk.comp:SetLightColor({
                        R=math.min(1,sk.color.R*cur.tint.R+flash*0.30),
                        G=math.min(1,sk.color.G*cur.tint.G+flash*0.32),
                        B=math.min(1,sk.color.B*cur.tint.B+flash*0.38),
                        A=1.0
                    })
                end)
            end
        end
        for _,fg in ipairs(dw.fogs) do
            if obj(fg.comp) then
                local baseD=math.max(fg.density,0.002)
                local wantD=math.min(0.085,math.max(cur.fogMin,baseD*cur.fogM))
                wCall("fog.den",function() fg.comp:SetFogDensity(wantD) end)
                wCall("fog.dist",function() fg.comp:SetStartDistance(math.max(80,fg.startDist*cur.startM)) end)
                wCall("fog.col",function() fg.comp:SetFogInscatteringColor(cur.tint) end)
            end
        end
        for _,wd in ipairs(dw.winds) do
            if obj(wd.comp) then
                wCall("wind.spd",function() wd.comp:SetSpeed(wd.speed*cur.windM) end)
                wCall("wind.str",function() wd.comp:SetStrength(wd.strength*cur.windM) end)
            end
        end
        -- Engine A native HLLWeatherManagerActor sync if level exposes a callable UFunction (never error on TrivialObject!)
        if obj(dw.nativeMgr) and not dw.nativeMgrUnsupported and dw.lastNativeIntensity~=cur.vfx then
            dw.lastNativeIntensity=cur.vfx
            local okNat=pcall(function()
                if type(dw.nativeMgr.SetWeatherState)=="function" then
                    dw.nativeMgr:SetWeatherState(cur.vfx)
                else
                    dw.nativeMgrUnsupported=true
                end
            end)
            if not okNat then dw.nativeMgrUnsupported=true end
        end
        if not dw.lastVisWritten or math.abs(cur.vis-dw.lastVisWritten)>=0.03 then
            dw.lastVisWritten=cur.vis
            write("weather_vis.txt",string.format("%.2f\n",cur.vis))
        end
    end
    local function restoreWeatherBaseline(b)
        local dw=b.dynWeather
        if not dw or not dw.baselined then return end
        applyWeatherBlend(b,dw,{sunM=1,skyM=1,fogM=1,fogMin=0,startM=1,windM=1,tint={R=1,G=1,B=1,A=1},vis=1.0,vfx=0},0)
        for _,s in ipairs(dw.suns) do if obj(s.comp) then pcall(function() s.comp:SetIntensity(s.intensity) end);pcall(function() s.comp:SetLightColor(s.color,true) end) end end
        for _,sk in ipairs(dw.skies) do if obj(sk.comp) then pcall(function() sk.comp:SetIntensity(sk.intensity) end);pcall(function() sk.comp:SetLightColor(sk.color) end) end end
        for _,fg in ipairs(dw.fogs) do if obj(fg.comp) then pcall(function() fg.comp:SetFogDensity(fg.density) end);pcall(function() fg.comp:SetStartDistance(fg.startDist) end);pcall(function() fg.comp:SetFogInscatteringColor(fg.color) end) end end
        for _,wd in ipairs(dw.winds) do if obj(wd.comp) then pcall(function() wd.comp:SetSpeed(wd.speed) end);pcall(function() wd.comp:SetStrength(wd.strength) end) end end
        write("weather_vis.txt","1.00\n")
        dw.active=false
    end
    local function advanceDynamicWeather(b,now,forceNext)
        local iniMode=(b.opt and b.opt.DynamicWeather) or 0
        if b.dynWeatherIniSeen~=iniMode then
            b.dynWeatherIniSeen=iniMode
            b.dynWeatherCmdMode=nil
        end
        local mode=(b.dynWeatherCmdMode~=nil) and b.dynWeatherCmdMode or iniMode
        if mode==0 then
            if b.dynWeather and b.dynWeather.active then restoreWeatherBaseline(b) end
            return "WEATHER_OFF"
        end
        if not b.dynWeather then
            b.dynWeather={climate=mapClimate(b.map),mode=0,idx=1,nextIdx=1,transStart=now,transDur=1,holdUntil=now,lastTick=0}
        end
        local dw=b.dynWeather
        snapshotWeatherBaseline(b)
        local presets=weatherPresetsForClimate(dw.climate,mode)
        local cycleSec=math.max(60,((b.opt and b.opt.DynamicWeatherCycleMin) or 5)*60)
        if dw.mode~=mode or not dw.active then
            dw.mode=mode;dw.active=true
            dw.idx=1;dw.nextIdx=math.min(2,#presets)
            dw.fromState=presets[1];dw.toState=presets[1]
            dw.transStart=now;dw.transDur=1
            dw.holdUntil=now+math.min(45,cycleSec*0.35)
            dw.nextLightningAt=now+12
            if obj(dw.nativeMgr) then pcall(function() dw.nativeMgr.bAllowTransitions=true end) end
            botFixLog(("DynamicWeather enabled mode=%d climate=%s cycle=%ds start=%s"):format(mode,dw.climate,cycleSec,presets[1].name))
        end
        if forceNext or now>=dw.holdUntil then
            dw.fromState=dw.curState or presets[dw.idx] or presets[1]
            dw.idx=(dw.idx%#presets)+1
            dw.toState=presets[dw.idx]
            dw.transStart=now
            dw.transDur=forceNext and 8.0 or math.min(55.0,cycleSec*0.28)
            dw.holdUntil=now+dw.transDur+cycleSec*(0.80+((math.floor(now*17)%40)*0.01))
            botFixLog(("DynamicWeather transition -> %s (dur=%.0fs vis=%.2f)"):format(dw.toState.name,dw.transDur,dw.toState.vis))
        end
        if not forceNext and now<(dw.lastTick or 0) then return dw.toState and dw.toState.name or "ok" end
        dw.lastTick=now+0.25
        local t=1.0
        if dw.transDur>0.1 then
            t=math.max(0,math.min(1,(now-dw.transStart)/dw.transDur))
            t=t*t*(3-2*t) -- smoothstep
        end
        local a,z=dw.fromState or presets[1],dw.toState or presets[1]
        local cur={
            sunM=lerp(a.sunM,z.sunM,t),
            skyM=lerp(a.skyM,z.skyM,t),
            fogM=lerp(a.fogM,z.fogM,t),
            fogMin=lerp(a.fogMin,z.fogMin,t),
            startM=lerp(a.startM,z.startM,t),
            windM=lerp(a.windM,z.windM,t),
            tint=lerpColor(a.tint,z.tint,t),
            vis=lerp(a.vis,z.vis,t),
            vfx=(t>0.5) and z.vfx or a.vfx,
            lightning=(t>0.5) and z.lightning or a.lightning,
        }
        dw.curState=cur
        local flash=0
        if cur.lightning then
            if now>=(dw.nextLightningAt or 0) then
                dw.flashUntil=now+0.28
                dw.nextLightningAt=now+11+((math.floor(now*31)%19))
            end
            if now<(dw.flashUntil or 0) then
                flash=math.max(0,(dw.flashUntil-now)/0.28)
            end
        end
        applyWeatherBlend(b,dw,cur,flash)
        return (dw.toState and dw.toState.name) or "clear"
    end
    local function ensureHumanSquadForRole(b,ps,roleKey)
        if roleKey=="ArmyCommander" then return ensureCommanderPlatoon(b,ps) end
        local pl=ps:GetPlatoon()
        if obj(pl) and pl.Team==b.side then return pl end
        local list=b.side==1 and b.state.AxisPlatoons or b.state.AlliesPlatoons
        for i=1,nitems(list,64) do
            local unit=list[i]
            if obj(unit) and unit.Team==b.side then
                pcall(function()
                    ps:SetPlatoon(unit)
                    if nitems(unit.Members)<6 then register(unit.Members,ps) end
                    ps.RepPlayerInfo.PlatoonIndex=i-1
                    unit:OnRep_Members()
                end)
                if obj(ps:GetPlatoon()) then return unit end
            end
        end
        return ensureCommanderPlatoon(b,ps)
    end
    local function command(b,now,args)
        local cmd=args[3]
        if cmd=="role" then
            local ps=b.pc.PlayerState
            if b.opt.FreeRoles~=1 then return "JOIN" end
            local wantKey=args[4]
            local value=roleValue(wantKey)
            if not value then return "ROLE_FAIL" end
            b.forcedRole=value
            if session and session.units==b then session.lastRole={team=b.side,id=value,key=wantKey} end
            ensureHumanSquadForRole(b,ps,wantKey)
            ps:SetPlayerRole(value)
            pcall(function() ps.RepPlayerInfo.PlayerRole=value end)
            if ps.PlayingState~=0 and not b.pc:IsDeploymentScreenVisible() then
                return "ROLE_QUEUED "..wantKey
            end
            if ps:GetPlayerRole()~=value then return "ROLE_FAIL" end
            return "ROLE "..wantKey
        end
        if cmd=="post" then
            if not b.hero or b.hero:IsSeated() then return "NO_POINT" end
            if post(b,now) then return b.personal.op and "POST" or "GARRISON" end
            return "BLOCKED"
        end
        if cmd=="clear_tanks" then
            return clearAllTanks(b,now)
        end
        if cmd=="weather" then
            local sub=tostring(args[4] or "next")
            if sub=="next" then
                local curM=(b.dynWeatherCmdMode~=nil) and b.dynWeatherCmdMode or ((b.opt and b.opt.DynamicWeather) or 0)
                if curM==0 then b.dynWeatherCmdMode=1 end
                local wn=advanceDynamicWeather(b,now,true)
                return "WEATHER "..tostring(wn)
            elseif sub=="set" then
                local m=math.max(0,math.min(3,math.floor(tonumber(args[5]) or 0)))
                b.dynWeatherCmdMode=m
                local wn=advanceDynamicWeather(b,now,m>0)
                return "WEATHER "..tostring(wn)
            end
            return "WEATHER_BAD"
        end
        if cmd=="discover_maps" then
            local gi=gs():GetGameInstance(b.state)
            local cnt=discoverOfficialRetailMaps(gi,true)
            return "MAPS "..tostring(cnt)
        end
        if cmd=="travel" then
            local target=tostring(args[4] or ""):match("^%s*(/Game/[%w_/%-]+[%?%w_=/%.%-]*)%s*$")
            if not target or not isValidMapTravelTarget(target) then return "BAD_MAP" end
            if startQuickTravel(target,"panel travel") then
                return "TRAVEL "..extractTravelLeaf(target)
            end
            return "TRAVEL_FAIL"
        end
        if cmd~="spawn" or #args~=11 then return "UNKNOWN" end
        local team=args[5]=="1" and 3-b.side or b.side
        local mode=args[6]
        if mode~="front" and mode~="hq" and mode~="aim" and mode~="xyz" and mode~="reargr" then return "NO_POINT" end
        local x,y,z,yaw=tonumber(args[7]),tonumber(args[8]),tonumber(args[9]),tonumber(args[11])
        if not x or not y or not z or not yaw or math.abs(x)>300000 or math.abs(y)>300000 or math.abs(z)>120000 or math.abs(yaw)>360 then return "NO_POINT" end
        local crewMode=tonumber(args[10]) or 0
        if isSpgModel(args[4]) then
            if b.opt.SpgEnabled~=1 and crewMode~=0 then crewMode=0 end
        else
            if b.opt.TanksEnabled~=1 and crewMode~=0 then crewMode=0 end
        end
        return spawn(b,now,args[4],team,mode,v3(x,y,z),math.rad(yaw),crewMode,false)
    end
    local function poll(b,now)
        if now<(b.pollAt or 0) then return end
        b.pollAt=now+.20
        local f=open("commands.txt")
        if not f then return end
        local line
        pcall(function()
            local sz=f:seek("end") or 0
            if (b.cursor or 0)>sz then b.cursor=0 end
            f:seek("set",b.cursor or 0)
        end)
        for _=1,32 do
            local s=f:read("*l")
            if not s then break end
            b.cursor=f:seek() or 0
            if s:sub(1,#b.stamp+1)==b.stamp.."|" and #s<512 then line=s;break end
        end
        f:close()
        if not line then return end
        local args={}
        for word in line:gmatch("[^|\r\n]+") do args[#args+1]=word end
        local seq=args[2]
        if not seq or not seq:match("^%d+$") or b.seenCmd[seq] then return end
        b.seenCmd[seq]=true;b.ack=seq
        local ok,msg=pcall(command,b,now,args)
        if not ok then note("Panel failed "..tostring(msg):sub(-160)) end
        info(b,ok and msg or "FAILED")
    end
    local function board(b,now)
        if now<(b.reportAt or 0) then return end
        b.reportAt=now+2.0
        local rows={}
        local n,m,tanks,vehicles=0,0,0,0
        local function add(ps)
            local r=row(b,ps)
            if not r then return end
            r.kills=math.max(r.kills,tonumber(get(ps,"NumKills")) or 0)
            r.deaths=math.max(r.deaths,tonumber(get(ps,"NumDeaths")) or 0)
            r.score=math.max(r.score,r.kills*10,tonumber(get(ps,"Score")) or 0)
            if (tonumber(get(ps,"NumKills")) or 0)<r.kills then set(ps,"NumKills",r.kills) end
            if (tonumber(get(ps,"NumDeaths")) or 0)<r.deaths then set(ps,"NumDeaths",r.deaths) end
            if (tonumber(get(ps,"Score")) or 0)<r.score then set(ps,"Score",r.score) end
            rows[#rows+1]=table.concat({r.team==b.side and 0 or 1,r.name,r.kills,r.deaths,math.floor(r.score)},"\t")
        end
        if obj(b.pc) and obj(b.pc.PlayerState) then add(b.pc.PlayerState) end
        for _,u in ipairs(b.slots) do
            if u.enabled and obj(u.ps) then
                add(u.ps)
                if u.alive then
                    if u.team==b.side then n=n+1 else m=m+1 end
                end
            end
        end
        for k,v in pairs(b.vehicles) do
            if obj(v.actor) and id(v.actor)==v.key then
                vehicles=vehicles+1
                if v.ai then tanks=tanks+1 end
            end
        end
        local at=b.here and ("%.0f, %.0f, %.0f"):format(b.here.X,b.here.Y,b.here.Z) or "-"
        if now>=(b.auditDue or 0) then
            b.auditDue=now+12.0
            local ns,fast=0,0
            for k,r in pairs(b.seats) do
                if not obj(r.s) or id(r.s)~=k then
                    b.seats[k]=nil
                else
                    ns=ns+1
                    local t=get(r.s,"SwitchTime")
                    if type(t)=="number" and t<=.20 then fast=fast+1 end
                end
            end
            local record={("map=%s vehicles=%d AI=%d seats=%d fast=%d AP=%d HE=%d AT=%d"):format(
                b.map,vehicles,tanks,ns,fast,b.AP or 0,b.HE or 0,b.AT or 0)}
            for _,v in pairs(b.vehicles) do
                if v.pos and obj(v.actor) and id(v.actor)==v.key then
                    local mot=(obj(v.motor) and v.motor) or read(function() return obj(v.actor) and v.actor:GetMovementComponent() or nil end)
                    local fwd=obj(mot) and read(function()return mot:GetForwardSpeed()end,0) or 0
                    local gear=obj(mot) and read(function()return mot:GetCurrentGear()end,0) or 0
                    local rpm=obj(mot) and read(function()return mot:GetEngineRotationSpeed()end,0) or 0
                    local function seatState(sn)
                        local s=get(v.actor,sn)
                        if not obj(s) then return "NONE" end
                        if isSeatOccupiedByHuman(b,s) then return "HUMAN" end
                        local o=get(s,"CurrentOccupant")
                        if not obj(o) then return "EMPTY" end
                        return "AI"
                    end
                    record[#record+1]=("%s team=%s mode=%d ai=%s drv=%s gun=%s spd=%.0f gear=%d rpm=%.0f yaw=%.1f pos=%.0f,%.0f,%.0f"):format(
                        v.name,tostring(v.team),v.crewMode or 0,tostring(v.ai==true),
                        seatState("DriverSeat"),seatState("GunnerSeat"),
                        fwd,gear,rpm,read(function()return obj(v.actor) and v.actor:K2_GetActorRotation().Yaw or 0 end,0),
                        v.pos.X,v.pos.Y,v.pos.Z)
                end
            end
            write("fleet.txt",table.concat(record,"\n").."\n")
        end
        write("score.tsv",table.concat(rows,"\n").."\n")
        write("status.txt",table.concat({b.stamp,b.ack,b.message,b.map,n,m,tanks,vehicles,at,b.AP or 0,b.HE or 0,b.AT or 0},"|").."\n")
        local activeH=math.max(1,b.lanHumanCount or 1)
        write("lan_status.txt",table.concat({
            "inMatch=1",
            "stamp="..tostring(b.stamp or ""),
            "map="..tostring(b.map or ""),
            "humans="..tostring(activeH),
            "maxHumans="..tostring(b.opt and b.opt.LanMaxPlayers or 16),
            "bots="..tostring((n or 0)+(m or 0)),
            "friendlyBots="..tostring(n or 0),
            "enemyBots="..tostring(m or 0),
            "tanks="..tostring(tanks or 0),
            "f1="..tostring(b.opt and b.opt.FactionTeam1 or 0),
            "f2="..tostring(b.opt and b.opt.FactionTeam2 or 0),
            "pve="..tostring(b.opt and b.opt.LanForceSameTeam or 1),
            "replacesBot="..tostring(b.opt and b.opt.LanHumanReplacesBot or 1),
            "port="..tostring(b.opt and b.opt.LanPort or 7777)
        },"\n").."\n")
    end
    local function hit(b,u,now,hs,hp)
        local life,p=u.lifeHUD,u.pawn
        if life and liveObj(b,p) and id(p)==life.key then
            if hs==nil then hs=p:GetHealthState() end
            if hp==nil then hp=p:GetCurrentHealth() end
            if hs~=2 or hp<=0 then death(b,p,u.ps,life,now)
            elseif hp<life.last then life.hitBy=attacker(b,p);life.hitAt=now end
        end
    end
    local function enforceZombieModeLive(b,now)
        local zTeam=(b.opt and (b.opt.ZombieTeam==1 or b.opt.ZombieTeam==2)) and b.opt.ZombieTeam or 0
        if zTeam==0 or now<(b.zombieEnforceAt or 0) then return end
        b.zombieEnforceAt=now+1.5
        -- 1. Purge any vehicle/tank/SPG/truck belonging to ZombieTeam (zero vehicles for zombies!)
        local purged=0
        for k,c in pairs(b.vehicles or {}) do
            if c and c.team==zTeam and obj(c.actor) then
                cleanupTankOccupantsAndDestroy(b,c.actor,c,k,now)
                purged=purged+1
            end
        end
        for _,clsName in ipairs({"BaseTank","BaseVehicle","HLLVehicle"}) do
            for _,veh in ipairs(all(clsName)) do
                if obj(veh) and sameWorld(b,veh) and teamOf(veh)==zTeam then
                    local vk=id(veh)
                    local rec=vk and b.vehicles and b.vehicles[vk] or nil
                    if rec then
                        cleanupTankOccupantsAndDestroy(b,veh,rec,vk,now)
                    else
                        pcall(function() veh:SetActorEnableCollision(false); veh:K2_DestroyActor() end)
                    end
                    purged=purged+1
                end
            end
        end
        if purged>0 then
            botFixLog(("[ZOMBIE-NO-VEH] purged=%d zombie-team(%d) vehicle(s)"):format(purged,zTeam))
            syncTeamBudgets(b,now)
        end
        -- 2. Enforce melee-only on any already-living zombie bots (handles live F8 ZombieTeam toggle mid-match!)
        local strippedBots=0
        local fi=effectiveFactionInfo(b,zTeam,b.map)
        for _,u in ipairs(b.slots or {}) do
            if u.alive and u.team==zTeam and obj(u.pawn) and myBody(u) then
                local p=u.pawn
                local curW=p.CurrentWeapon
                local inv=p.Inventory
                local cnt=nitems(inv,32)
                local nonMeleeCnt=0
                local meleeW=nil
                for i=1,cnt do
                    local iw=inv[i]
                    if obj(iw) and kind(iw,"/Script/HLL.ShooterWeapon") then
                        if Looks.isMeleeWeaponKey(extractWeaponKey(iw)) then
                            meleeW=meleeW or iw
                        else
                            nonMeleeCnt=nonMeleeCnt+1
                        end
                    end
                end
                local curIsMelee=obj(curW) and Looks.isMeleeWeaponKey(extractWeaponKey(curW))
                if (not curIsMelee) or (nonMeleeCnt>0) then
                    if not obj(meleeW) then
                        local pos=loc(p)
                        if pos then
                            meleeW=spawnRoleWeaponForBot(b,u,b.game,b.gm,trans(pos,0),p,Looks.meleeWeaponCandidates(fi))
                        end
                    end
                    if obj(meleeW) then
                        for i=1,cnt do
                            local iw=inv[i]
                            if obj(iw) and not same(iw,meleeW) then
                                inv[i]=nil
                                pcall(function() iw:SetActorHiddenInGame(true); iw:K2_DestroyActor() end)
                            end
                        end
                        local idx1=(b.primary or 0)+1
                        inv[idx1]=meleeW
                        if not curIsMelee then
                            pcall(function() p:EquipSlot(b.primary or 0,false,false) end)
                            if not obj(p.CurrentWeapon) or not same(p.CurrentWeapon,meleeW) then
                                pcall(function() p.CurrentWeapon=meleeW; p:OnRep_CurrentWeapon(nil) end)
                            end
                        end
                        strippedBots=strippedBots+1
                    end
                end
            end
        end
        if strippedBots>0 then
            botFixLog(("[ZOMBIE-EQUIP] live-converted %d bot(s) on team=%d to melee-only"):format(strippedBots,zTeam))
        end
    end
    local function enforceTankBattleModeLive(b,now)
        if not isTankBattleMode(b) or now<(b.tbEnforceAt or 0) then return end
        b.tbEnforceAt=now+1.5
        -- Ensure zero AI infantry slots remain alive (handles live F8 toggle mid-match!)
        local retiredSlots=0
        for _,u in ipairs(b.slots or {}) do
            if u.enabled or u.alive then
                retireSlotFull(b,u,now,true)
                retiredSlots=retiredSlots+1
            end
        end
        if retiredSlots>0 then
            if obj(b.state) then pcall(compactDeadBots,b,b.state) end
            botFixLog(("[TANK-BATTLE-0INF] retired %d AI infantry slot(s)"):format(retiredSlots))
        end
        -- Clean up any LIVING unseated stray non-human ShooterBot outside any live tank's tracked crew
        -- (skip dead/dying crew ragdolls so destroyed tank crews never spam K2_DestroyActor!)
        local crewPawns={}
        for _,c in pairs(b.vehicles or {}) do
            if c and c.crew and live(c) then
                for _,m in pairs(c.crew) do
                    if m and obj(m.pawn) then
                        local pk=id(m.pawn)
                        if pk then crewPawns[pk]=true end
                    end
                end
            end
        end
        local strays=0
        for _,bot in ipairs(all("ShooterBot")) do
            if obj(bot) and sameWorld(b,bot) and not isAnyHumanPawn(b,bot) and healthy(bot) then
                local bk=id(bot)
                local seated=read(function() return bot:IsSeated()==true end,false)
                if not seated and (not bk or not crewPawns[bk]) then
                    local ctrl=read(function() return bot:GetController() end)
                    if obj(ctrl) and kind(ctrl,"/Script/HLL.ShooterAIController") then
                        pcall(function() ctrl:UnPossess() end)
                    end
                    pcall(function() bot:SetActorHiddenInGame(true); bot:SetActorEnableCollision(false); bot:K2_DestroyActor() end)
                    strays=strays+1
                end
            end
        end
        if strays>0 then
            botFixLog(("[TANK-BATTLE-0INF] cleaned %d unseated stray AI bot(s)"):format(strays))
        end
    end
    -- Non-MG mount/bipod suppression runs natively at 60Hz in C++ (SuppressLocalHumanNonMgMount).
    local function tick(b,now)
        if not b.opt then return end
        guard(b,"player",player,b,now)
        guard(b,"capture",capture,b,now)
        guard(b,"seats",survey,b,now)
        guard(b,"kit",commander,b,now)
        guard(b,"personal",keep,b,now)
        guard(b,"panel",poll,b,now)
        guard(b,"armor",armor,b,now)
        guard(b,"dynamic weather",advanceDynamicWeather,b,now,false)
        guard(b,"zombie",enforceZombieModeLive,b,now)
        guard(b,"tankbattle",enforceTankBattleModeLive,b,now)
    end
    return {settings=function(b,now)guard(b,"settings",settings,b,now)end,tick=tick,
        board=function(b,now)guard(b,"board",board,b,now)end,hit=function(b,u,now,hs,hp)guard(b,"score",hit,b,u,now,hs,hp)end,
        syncBudgets=function(b,now)guard(b,"budgets",syncTeamBudgets,b,now)end}
end)()

-- Auto-redeploy infantry bots left far behind the active Strongpoint whenever a much closer
-- friendly Garrison / Squad Outpost is open (supports Offensive A->B distance-adaptive pacing,
-- rapid post-loss defender fallback wave, and long-distance post-consolidation attacker catch-up).
local function checkFarRedeploy(b,bot,p,st,now)
    if bot.bornLife~=bot.life then bot.bornLife=bot.life;bot.bornAt=now end
    local goal,section=squadGoal(b,bot,p)
    if not goal then return false end
    local td=b.director and b.director.teams and b.director.teams[bot.team]
    local role=section and section.order and section.order.role
    local isOff=b.director and b.director.isOffensive
    -- Attacker Consolidate Hold: do not teleport attackers ahead to the next sector during consolidation window!
    if role=="attack" and td and now<(td.atkGrUnlockAt or 0) then
        return false
    end
    local curDist=dist(p,goal.at)
    local ax,ay=(td and td.ax) or 0,(td and td.ay) or 0
    -- Positive proj = HQ-ward (safe behind B); Negative proj = enemy-ward (stranded in lost old sector A!)
    local botProj=(ax~=0 or ay~=0) and ((p.X-goal.at.X)*ax+(p.Y-goal.at.Y)*ay) or 0
    local strandedEnemySide=(role=="defend") and isOff and (ax~=0 or ay~=0) and (botProj<-2500)
    local justFallbackBorn=(bot.born and td and td.fallbackSince and bot.born>=td.fallbackSince and (now-bot.born)<6.0)
    local isFallbackDef=(role=="defend") and td and now<(td.fallbackUntil or 0) and not justFallbackBorn
        and ((strandedEnemySide and curDist>7500) or curDist>14000)
    -- Anti-vanish guard: NEVER destroy a live bot near or in front of the human player!
    if b.here then
        local humProtectR=isFallbackDef and 8500 or 12000
        if dist(p,b.here)<humProtectR then return false end
    end
    -- Timestamped hurt check (fixes sticky bot.hurtPending permanent lock!):
    -- Emergency defender fallback only pauses 1.5s after taking damage; normal far-redeploy pauses 4.0s.
    local hurtGrace=isFallbackDef and 1.5 or 4.0
    if bot.lastHurtAt and (now-bot.lastHurtAt)<hurtGrace then return false end

    local isAtkFwdWave=(role=="attack") and isOff and td and td.atkFwdWaveAt and td.atkFwdWaveUntil
        and now>=td.atkFwdWaveAt and now<td.atkFwdWaveUntil and curDist>38000 and (now-(bot.bornAt or now))>=6
    if isFallbackDef then
        -- Defender Fallback Fast-Track: bypass 12s bornAt, 4.5s redeployAt, and 0.55s global bottleneck!
        -- Allow up to 8 fallback redeploys per 0.25s burst, prioritizing Squad Leaders (bot.leader) FIRST.
        if now>=(td.fbBurstAt or 0) then
            td.fbBurstAt=now+0.25
            td.fbBurstCount=0
        end
        if (td.fbBurstCount or 0)>=8 then return false end
        if not bot.leader and now<(td.fallbackSince or 0)+0.8 then
            for _,s in ipairs(b.slots) do
                if s.alive and s.team==bot.team and s.leader and s.pos and (not s.lastHurtAt or (now-s.lastHurtAt)>=1.5) then
                    local sSec=b.sections and b.sections[s.team] and b.sections[s.team][s.unit]
                    local sRole=sSec and sSec.order and sSec.order.role
                    if sRole=="defend" and dist(s.pos,goal.at)>14000 then
                        return false
                    end
                end
            end
        end
    elseif isAtkFwdWave then
        if now>=(td.atkBurstAt or 0) then
            td.atkBurstAt=now+0.35
            td.atkBurstCount=0
        end
        if (td.atkBurstCount or 0)>=4 then return false end
    else
        if now<(bot.redeployAt or 0) or now<(b.nextFarRedeploy or 0) then return false end
        if now-(bot.bornAt or now)<12 then return false end
        bot.redeployAt=now+4.5+(bot.num%5)*.35
        local urgentDef=role=="defend"
            and (section.order.reason=="losingDef" or section.order.reason=="criticalDef" or isOff)
        local farThresh=(strandedEnemySide and 11500) or (urgentDef and 18000) or (isOff and 26000 or 32000)
        if curDist<farThresh then return false end
    end
    local myPlatoon=read(function()return bot.ps:GetPlatoon()end)
    local myOpKey=b.posts and b.posts[bot.team..":"..bot.unit] and b.posts[bot.team..":"..bot.unit].key
    local sp=st.RegisteredSpawns
    local bestDist
    for i=1,nitems(sp,512) do
        local a=sp[i]
        if obj(a) and a.m_OwningTeam==bot.team and not a:IsSpawningBlocked() then
            local isGr=kind(a,"/Script/HLL.Garrison")
            local isOp=not isGr and kind(a,"/Script/HLL.Outpost")
            local isAir=not isGr and not isOp and isDynamicSpawn(a)
            local allow=isGr or isAir
            if isOp then
                local opPlat=read(function()return a.m_OwningPlatoon or a.m_owningPlatoon end)
                allow=(id(a)==myOpKey) or (obj(myPlatoon) and obj(opPlat) and same(opPlat,myPlatoon))
            end
            if allow then
                local at=loc(a)
                if at then
                    local sd=dist(at,goal.at)
                    local defSideOk=true
                    if (isFallbackDef or strandedEnemySide) and (ax~=0 or ay~=0) and sd>8500 then
                        local proj=(at.X-goal.at.X)*ax+(at.Y-goal.at.Y)*ay
                        if proj<-5000 then defSideOk=false end
                    end
                    if defSideOk and (not bestDist or sd<bestDist) then bestDist=sd end
                end
            end
        end
    end
    if isFallbackDef then
        local needGain=strandedEnemySide and 2000 or 3500
        if bestDist and (bestDist+needGain<curDist or (strandedEnemySide and bestDist<18000)) then
            td.fbBurstCount=(td.fbBurstCount or 0)+1
            b.farRedeploys=(b.farRedeploys or 0)+1
            if b.farRedeploys<=15 or b.farRedeploys%15==0 then
                note(("%s fallback fast-redeploy leader=%s enemySide=%s dist=%.0fm -> nearestSpawn=%.0fm total=%d"):format(
                    bot.tag,tostring(bot.leader==true),tostring(strandedEnemySide),curDist/100,bestDist/100,b.farRedeploys))
            end
            fallen(b,bot,st,now)
            bot.nextLife=now+(bot.leader and (1.0+(bot.num%4)*0.3) or (1.6+(bot.num%6)*0.35))
            return true
        end
        return false
    end
    if isAtkFwdWave then
        if bestDist and bestDist+15000<curDist then
            td.atkBurstCount=(td.atkBurstCount or 0)+1
            b.farRedeploys=(b.farRedeploys or 0)+1
            fallen(b,bot,st,now)
            bot.nextLife=now+(2.5+(bot.num%5)*0.45)
            return true
        end
        return false
    end
    local urgentDef=role=="defend"
        and (section.order.reason=="losingDef" or section.order.reason=="criticalDef" or isOff)
    local gainNeed=strandedEnemySide and 4000 or (urgentDef and 8500 or 14000)
    if bestDist and (bestDist+gainNeed<curDist or (curDist>48000 and bestDist+7500<curDist)) then
        b.nextFarRedeploy=now+(strandedEnemySide and .25 or .55)
        b.farRedeploys=(b.farRedeploys or 0)+1
        if b.farRedeploys<=10 or b.farRedeploys%15==0 then
            note(("%s far redeploy dist=%.0fm -> nearestGR=%.0fm total=%d"):format(
                bot.tag,curDist/100,bestDist/100,b.farRedeploys))
        end
        fallen(b,bot,st,now)
        if strandedEnemySide then
            bot.nextLife=now+(2.5+(bot.num%5)*0.4)
        end
        return true
    end
    return false
end
-- Pure native 3P AnimGraph observer (NO ForceFullBody puppet montage, NO mid-life InitAnim nuking!).
-- Native C++ Hook_AShooterBot_Tick -> HLLAI::PostBotTick defeats the 50m URO overwrite every frame so the
-- native UHLLThirdPersonAnimInstance runs uninterrupted from 0m to 145m with full AimOffset & 8-way BlendSpace.
local function _wasRendered(m) return m:WasRecentlyRendered(0.5) end
local function verifyBotLocomotionAnim(b,bot,now)
    local p,w=bot.pawn,bot.weapon
    if not obj(p) or not obj(p.Mesh) or not obj(w) then return end
    local m=p.Mesh
    local meshKey=id(m.SkeletalMesh)
    if bot.meshChecked~=meshKey then
        -- Keep mesh ticking after a uniform swap without overwriting C++ SignificanceManager LOD.
        refreshBotMesh(m,false)
        pcall(refreshBotMesh,p.HeadMesh,false)
        pcall(refreshBotMesh,w.Mesh3P,false)
        if not obj(m:GetAnimInstance()) and obj(m.AnimClass) then m:SetAnimationMode(0) end
        bot.meshChecked=meshKey
        bot.animSetChecked=false
    end
    if not bot.animSetChecked then
        local anim=m:GetAnimInstance()
        if obj(anim) then
            local selected=read(function() return anim.AnimSet end)
            if not obj(selected) or short(selected):find("Unarmed",1,true) then
                local native=read(function() return w:GetTPPAnimationSet() end)
                if kind(native,"/Script/HLL.WeaponTPPAnimationSet") then
                    pcall(function() anim.AnimSet=native end)
                end
            end
            bot.animSetChecked=true
        end
    end
    -- Diagnostic 10Hz foot_l/foot_r socket probe is gated OFF by default (DEBUG_STRIDE_PROBE = false).
    if not DEBUG_STRIDE_PROBE then return end
    if not same(w,p.CurrentWeapon) then return end
    local anim=m:GetAnimInstance()
    if not obj(anim) then return end
    local selected=read(function() return anim.AnimSet end)
    local camDist=(b.here and bot.pos) and dist(b.here,bot.pos) or 999999
    local near=camDist<12500
    if not near or now<(bot.nextStride or 0) then bot.strideProbe=nil;return end
    local okR,vis=pcall(_wasRendered,m)
    if okR and vis==false then bot.strideProbe=nil;return end
    local move=p:GetMovementComponent()
    if not obj(move) then return end
    local v=vec(move.Velocity)
    local spd=v and math.sqrt(v.X*v.X+v.Y*v.Y) or 0
    if spd<110 or move.MovementMode~=1 or p:GetCharacterStance()~=0 then bot.strideProbe=nil;return end
    local flName,frName=FName("foot_l",1),FName("foot_r",1)
    if not m:DoesSocketExist(flName) or not m:DoesSocketExist(frName) then bot.nextStride=now+20;return end
    local fl,fr=vec(m:GetSocketLocation(flName)),vec(m:GetSocketLocation(frName))
    if not fl or not fr then return end
    local rot=p:K2_GetActorRotation()
    local yaw=math.rad(rot and rot.Yaw or 0)
    local proj=(fl.X-fr.X)*math.cos(yaw)+(fl.Y-fr.Y)*math.sin(yaw)
    local lift=math.abs(fl.Z-fr.Z)
    local st=bot.strideProbe
    if not st or st.life~=bot.life or now-st.at>.35 then
        st={life=bot.life,n=0,minP=proj,maxP=proj,maxLift=lift,minLift=lift}
        bot.strideProbe=st
    end
    st.at=now
    st.n=st.n+1
    if proj<st.minP then st.minP=proj end
    if proj>st.maxP then st.maxP=proj end
    if lift>st.maxLift then st.maxLift=lift end
    if lift<st.minLift then st.minLift=lift end
    bot.due=math.min(bot.due,now+0.095)
    if st.n>=7 then
        bot.strideProbe=nil
        bot.nextStride=now+4.5+(bot.num%4)*.6
        local span=st.maxP-st.minP
        local frozen=span<5 and st.maxLift-st.minLift<2.5
        -- Safe cleanup ONLY if a finished vault montage lingered; NEVER call InitAnim(true) or ForceFullBody!
        local active=anim:GetCurrentActiveMontage()
        if frozen and obj(active) and not w:IsReloading() and not p:IsFiring() then
            local name=short(active):lower()
            if (name:find("vault") or name:find("climb")) and not anim:Montage_IsPlaying(active) then
                anim:Montage_Stop(.12,active)
            end
        end
        if not frozen and bot.num>8 then return end
        local aSpd=read(function() return anim.CharacterSpeed end,-1)
        local aAimY=read(function() return anim.CharacterAimYaw end,0)
        local aMov=read(function() return anim.IsCharacterMoving end,"?")
        local aRun=read(function() return anim.IsCharacterRunning end,"?")
        local aMM=read(function() return anim.CharacterMovementMode end,"?")
        local uro=read(function() return m.bEnableUpdateRateOptimizations end,"?")
        note(("AnimStrideProof %s life=%d d=%.0fm worldSpd=%.0f animSpd=%.0f aimYaw=%.0f uro=%s mov=%s run=%s mm=%s animSet=%s footSpanCm=%.1f maxLiftCm=%.1f frozen=%s"):format(
            bot.tag,bot.life,camDist/100,spd,type(aSpd)=="number" and aSpd or -1,type(aAimY)=="number" and aAimY or 0,
            tostring(uro),tostring(aMov),tostring(aRun),tostring(aMM),
            short(selected),span,st.maxLift,tostring(frozen)))
    end
end
-- Ultra-low-CPU lifecycle watchdog ONLY (ZERO traces, ZERO movement/aim/combat in Lua;
-- 100% of AI movement, navigation, vaulting, crouching/proning & firing runs in C++ HLLBotFix!).
local function think(b,bot,st,now)
    bot.due=now+.48+(bot.num%5)*.05
    if not myBody(bot) or not healthy(bot.pawn) or bot.pawn:GetHealthState()~=2 or checkHealth(b,bot,now) then
        fallen(b,bot,st,now);return
    end
    local p=loc(bot.pawn)
    if not p or not obj(bot.ps) or not bot.ps.bIsABot or who(bot.ps)~=bot.team
        or not same(bot.ps,bot.pawn.PlayerState) then
        return
    end
    bot.pos=p
    local okD,errD=pcall(Looks.inspect,b,bot,now)
    if not okD then bot.checkDress=now+10;once(b,"dressError","appearance readback: "..tostring(errD):sub(-180)) end
    local okV,errV=pcall(verifyBotLocomotionAnim,b,bot,now)
    if not okV then once(b,"strideError","stride probe: "..tostring(errV):sub(-160)) end
    rosterStep(b,bot,now)
    checkFarRedeploy(b,bot,p,st,now)
end

local IdleHands=(function()
    local function unset(row)
        local c=row.part
        if not obj(c) or id(c)~=row.key or not same(c:GetOwner(),row.owner) then return end
        if row.opt and c.bEnableUpdateRateOptimizations==false then c.bEnableUpdateRateOptimizations=true end
        if row.tick and c.VisibilityBasedAnimTickOption==0 then c.VisibilityBasedAnimTickOption=row.tick end
        if row.delay and c:GetComponentTickInterval()==0 then c:SetComponentTickInterval(row.delay) end
    end
    local function bind(c,owner)
        local r={part=c,key=id(c),owner=owner}
        if c.bEnableUpdateRateOptimizations==true then
            r.opt=true;c.bEnableUpdateRateOptimizations=false
        end
        local option=c.VisibilityBasedAnimTickOption
        if type(option)=="number" and option>0 and option<6 then r.tick=option;c.VisibilityBasedAnimTickOption=0 end
        local dt=read(function()return c:GetComponentTickInterval() end)
        if type(dt)=="number" and dt>0 and dt<=.2 then
            r.delay=dt;pcall(function() c:SetComponentTickInterval(0) end)
        end
        return r
    end
    local function unwind(q)
        if q.wrote then
            local a=q.arm
            local v=obj(a) and vec(a.RelativeLocation)
            if v and same(a:GetOwner(),q.hero) and same(a:GetAttachParent(),q.parent)
                and poseDistance(v,q.wrote)<.006 then
                a:K2_SetRelativeLocation(q.home,false,{},false)
            end
            q.wrote=nil
        end
        q.home=nil;q.prev=nil;q.slow=nil;q.prevStep=nil;q.samples=0;q.untilAt=nil
    end
    local function clear(x)
        local q=x.handFrame
        if not q then return end
        x.handFrame=nil;x.restoreHands=nil
        pcall(unwind,q)
        if q.one then pcall(unset,q.one) end
        if q.two then pcall(unset,q.two) end
    end
    local function diff(a,b) return v3(a.X-b.X,a.Y-b.Y,a.Z-b.Z) end
    local function dot(a,b) return a.X*b.X+a.Y*b.Y+a.Z*b.Z end
    local function lerp(a,b,u) return step(a,(b.X-a.X)*u,(b.Y-a.Y)*u,(b.Z-a.Z)*u) end
    local function held(a,name)
        local t=a:GetSocketTransform(name,2)
        return t and vec(t.Translation)
    end
    local function filter(q,w,now)
        local r=q.arm.RelativeRotation
        local root=vec(q.arm.RelativeLocation)
        if not r or not root then unwind(q);return end
        if q.wrote and poseDistance(root,q.wrote)>.006 then
            q.wrote=nil;unwind(q);q.pause=now+1.4;return
        end
        local l,h=held(q.arm,q.left),held(q.arm,q.right)
        if not l or not h then unwind(q);return end
        local span=poseDistance(l,h)
        if span<8 or span>89 then unwind(q);return end
        local mid=lerp(l,h,.5)
        local prev=q.prev
        q.prev={l=l,r=h,m=mid,time=now}
        if not prev then q.home=root;q.slow=mid;return end
        local dt=now-prev.time
        if dt<=0 or dt>.09 or poseDistance(prev.l,l)>1.2 or poseDistance(prev.r,h)>1.2
            or (not q.wrote and poseDistance(root,q.home)>.006) then unwind(q);return end
        local dl,dr=diff(l,prev.l),diff(h,prev.r)
        local swing=diff(mid,prev.m)
        q.samples=(q.samples or 0)+1
        if q.prevStep and dot(swing,q.prevStep)<-.00048 and dot(dl,dr)>.00018 then
            q.flips=q.flips+1;q.untilAt=now+.34
        end
        q.prevStep=swing
        q.slow=lerp(q.slow,mid,1-math.exp(-dt*15))
        local weight=q.untilAt and math.min(1,math.max(0,(q.untilAt-now)*10)) or 0
        if q.samples<5 or (weight==0 and not q.wrote) then return end
        local offset=diff(q.slow,mid)
        local gain=weight*math.min(.74,.36/math.max(.001,math.sqrt(dot(offset,offset))))
        local function rotAxes(rot)
            local y,p,k=math.rad(rot.Yaw),math.rad(rot.Pitch),math.rad(rot.Roll)
            local cy,sy,cp,sp,cr,sr=math.cos(y),math.sin(y),math.cos(p),math.sin(p),math.cos(k),math.sin(k)
            return v3(cp*cy,cp*sy,sp),v3(sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp),
                v3(-cr*sp*cy-sr*sy,-cr*sp*sy+sr*cy,cr*cp)
        end
        local x,y,z=rotAxes(r)
        local function val(k)
            return gain*(x[k]*offset.X+y[k]*offset.Y+z[k]*offset.Z)
        end
        local pos=step(q.home,val("X"),val("Y"),val("Z"))
        if weight==0 or poseDistance(root,pos)>.002 then
            q.arm:K2_SetRelativeLocation(pos,false,{},false)
            q.wrote=weight>0 and pos or nil
            q.applied=q.applied+1
        end
    end
    local function update(x)
        local f=x.rifleFrame
        if not f or x.unitError or x~=session or x.leaving or not x.finite or not x.listen or x.explorer
            or not x.units or x.units.locked or x.units.foreign then clear(x);return end
        local p,now=f.hero,f.now
        local q=x.handFrame
        local w=p.CurrentWeapon
        if q and (not same(w,q.gun) or not same(p,q.hero) or not same(q.arm,p.Mesh_1P)
            or not obj(w) or not same(q.mesh,w.Mesh_1P)) then clear(x);q=nil end
        if not q then
            if now<(x.handCheck or 0) then return end
            x.handCheck=now+.32
            if not kind(w,"/Script/HLL.ShooterWeapon") or not same(w.MyPawn,p) or not same(p,f.pc.AcknowledgedPawn)
                or not same(p:GetController(),f.pc) or not same(p.PlayerState,f.pc.PlayerState)
                or p.PlayerState.bIsABot or not f.pc:IsLocalController() then return end
            local a,m=p.Mesh_1P,w.Mesh_1P
            if not obj(a) or not obj(m) or not same(a:GetOwner(),p) or not same(m:GetOwner(),w)
                or not same(m:GetAttachParent(),a) or not p:IsFirstPerson()
                or same(a,p.Mesh) or same(a,p.RootComponent) or same(m,w.Mesh3P) or not obj(a:GetAnimInstance()) then return end
            q={hero=p,gun=w,arm=a,mesh=m,parent=a:GetAttachParent(),flips=0,applied=0,report=now+4,pause=now+.75}
            x.handFrame=q;x.restoreHands=clear
            q.one=bind(a,p);q.two=bind(m,w)
            local l,r=FName("hand_l",1),FName("hand_r",1)
            if obj(q.parent) and a:DoesSocketExist(l) and a:DoesSocketExist(r) then q.left=l;q.right=r end
        end
        if not q.left then return end
        if now<q.pause then return end
        local a=q.arm:GetAnimInstance()
        local clip=read(function()return w.CurrentClipInfo.CurrentAmmoInWeapon end)
        local sameClip=q.ammo==clip and type(clip)=="number"
        q.ammo=clip
        local v=vec(p:GetVelocity())
        if not sameClip or not v or dot(v,v)>5 or not obj(a) or (a.IsAiming~=false and a.IsAiming~=0)
            or w:IsReloading() or p:IsSeated() or obj(a:GetCurrentActiveMontage()) or not p:IsFirstPerson()
            or not same(q.mesh:GetAttachParent(),q.arm) or not same(q.arm:GetAttachParent(),q.parent)
            or not same(q.gun.MyPawn,p) or not q.arm:IsVisible() then
            unwind(q);q.pause=now+.23;return
        end
        filter(q,w,now)
    end
    return {update=update,clear=clear}
end)()

local function ensureMapStartLog(b,now,force)
    if not b or b.mapStartLogged then return end
    b.mapStartAt=b.mapStartAt or now
    local ready=(b.rows and #b.rows>0 and b.director~=nil)
    if not force and not ready and (now-b.mapStartAt)<6.0 then return end
    local isOff=(b.director and b.director.isOffensive) or (b.map and b.map:find("_off",1,true)~=nil)
    local isSkir=(b.director and b.director.isSkirmish) or (b.map and b.map:find("_skirmish",1,true)~=nil)
        or (not isOff and b.rows and #b.rows==1)
    local mode=isOff and "Offensive" or (isSkir and "Skirmish" or "Warfare")
    local sectors=(b.rows and #b.rows) or 0
    local hasAxisAtk=b.director and b.director.teams and b.director.teams[1] and b.director.teams[1].atk~=nil
    local hasAlliesAtk=b.director and b.director.teams and b.director.teams[2] and b.director.teams[2].atk~=nil
    local atkTeam="None"
    if hasAxisAtk and hasAlliesAtk then atkTeam="Both"
    elseif hasAxisAtk then atkTeam="Axis"
    elseif hasAlliesAtk then atkTeam="Allies"
    elseif isOff and b.rows and #b.rows>0 then
        local axOwned,alOwned=0,0
        for _,s in ipairs(b.rows) do
            if s.team==1 then axOwned=axOwned+1 elseif s.team==2 then alOwned=alOwned+1 end
        end
        if axOwned>0 and alOwned==0 then atkTeam="Allies"
        elseif alOwned>0 and axOwned==0 then atkTeam="Axis" end
    end
    b.mapStartMode=mode
    b.mapStartAtkTeam=atkTeam
    b.mapStartSectors=sectors
    b.mapStartLogged=true
    botFixLog(("AUTOTEST_MAP_START map=%s mode=%s sectors=%d atkTeam=%s"):format(
        tostring(b.map),mode,sectors,atkTeam))
end

local function checkAutoTestMapEnd(b,gm,st,now,phase)
    if not b or b.mapEndLogged then return end
    local isPost=(phase=="WaitingPostMatch" or phase=="LeavingMap" or phase=="GameOver"
        or (type(phase)=="string" and (phase:find("PostMatch",1,true)~=nil
            or phase:find("GameOver",1,true)~=nil or phase:find("Leaving",1,true)~=nil)))
    local rem=liveObj(b,st) and tonumber(read(function() return st.RemainingTime end)) or nil
    if rem and rem>5 then b.sawPositiveClock=true end
    local axisSec,alliesSec,totalSec=0,0,0
    local usedState=false
    if liveObj(b,st) then
        local a=read(function() return st.m_sectors end)
        if a then
            local n=read(function() return nitems(a,128) end,0)
            for i=1,n do
                local s=read(function() return a[i] end)
                if s and read(function() return s.bInPlay end,false) then
                    totalSec=totalSec+1
                    usedState=true
                    local own=read(function() return s.OwningTeam end,0)
                    if own==1 then axisSec=axisSec+1
                    elseif own==2 then alliesSec=alliesSec+1 end
                end
            end
        end
    end
    if not usedState and b.rows then
        for _,r in ipairs(b.rows) do
            totalSec=totalSec+1
            if r.team==1 then axisSec=axisSec+1
            elseif r.team==2 then alliesSec=alliesSec+1 end
        end
    end
    local isOff=(b.mapStartMode=="Offensive") or (b.director and b.director.isOffensive) or (b.map and b.map:find("_off",1,true)~=nil)
    local isSkir=(b.mapStartMode=="Skirmish") or (b.director and b.director.isSkirmish) or (b.map and b.map:find("_skirmish",1,true)~=nil)
    local mode=b.mapStartMode or (isOff and "Offensive" or (isSkir and "Skirmish" or "Warfare"))
    local reason
    if isPost then
        reason="postmatch"
    elseif totalSec>=2 and (now-(b.mapStartAt or now))>=5.0 then
        if isOff then
            local atk=b.mapStartAtkTeam
            if (atk=="Axis" and axisSec>=totalSec) or (atk=="Allies" and alliesSec>=totalSec) then
                reason="5_0"
            end
        else
            if axisSec>=totalSec or alliesSec>=totalSec then
                reason="5_0"
            end
        end
    end
    if not reason and b.sawPositiveClock and rem and rem<=2.0 then
        reason="timer"
    end
    if not reason then return end
    ensureMapStartLog(b,now,true)
    b.mapEndLogged=true
    local winner="Draw"
    if isOff then
        local atk=b.mapStartAtkTeam
        if atk=="Axis" then
            winner=(axisSec>=totalSec and totalSec>0) and "Axis" or "Allies"
        elseif atk=="Allies" then
            winner=(alliesSec>=totalSec and totalSec>0) and "Allies" or "Axis"
        else
            if axisSec>alliesSec then winner="Axis" elseif alliesSec>axisSec then winner="Allies" end
        end
    else
        if axisSec>alliesSec then winner="Axis"
        elseif alliesSec>axisSec then winner="Allies" end
    end
    local elapsed=math.floor(math.max(0,(now or 0)-(b.mapStartAt or now or 0))+0.5)
    botFixLog(("AUTOTEST_MAP_END map=%s mode=%s reason=%s winner=%s axisSec=%d alliesSec=%d flips=%d elapsed=%d"):format(
        tostring(b.map),mode,reason,winner,axisSec,alliesSec,b.sectorFlips or 0,elapsed))
end

local function watchMatch(x)
    if not x or x~=session or not x.listen or not x.round or x.leaving or not x.active
        or x.active~=x.expected or x.explorer or not obj(x.gi) or not x.units then return end
    x.viewPoll=(x.viewPoll or 0)-1
    if x.viewPoll>0 then return end
    x.viewPoll=60
    pcall(function()
        if level(x.gi)~=x.active then return end
        local g=gs()
        local gm,st=g:GetGameMode(x.gi),g:GetGameState(x.gi)
        if not obj(gm) or gm.IsExplorer or not obj(st) then return end
        local phase=str(gm:GetMatchState())
        if phase~=x.viewMatch then
            x.viewMatch=phase
            log("Match phase="..phase.." clock="..tostring(st.RemainingTime))
        end
        local now=g:GetTimeSeconds(gm)
        if phase~="InProgress" then
            pcall(updateWorld,x.units,st,now+1.2)
        end
        pcall(checkAutoTestMapEnd,x.units,gm,st,now,phase)
    end)
end

local function freeze(b,why)
    if b.locked then return end
    b.locked=true
    pcall(Posts.stop,b)
    note("paused: "..tostring(why):sub(1,480))
end
local function isolate(b,bot,st,now,detail)
    bot.faults=bot.faults+1
    local stage=bot.stage
    local body,owner=short(bot.pawn),short(bot.ai)
    local current=read(function() return short(bot.ai:K2_GetPawn()) end,"-")
    local attached=read(function() return short(bot.pawn.PlayerState) end,"-")
    if bot.faults<=2 or bot.faults%5==0 then
        note(("%s isolated stage=%s failure=%d ai=%s body=%s current=%s state=%s/%s cause=%s"):format(
            bot.tag,tostring(stage),bot.faults,owner,body,current,attached,short(bot.ps),tostring(detail):sub(-160)))
    end
    local cleared,why=pcall(fallen,b,bot,st,now)
    if not cleared then
        bot.alive=false;bot.nextLife=math.huge
        note(bot.tag.." slot disabled after cleanup error: "..tostring(why):sub(-170))
    else
        bot.nextLife=now+math.min(40,3*bot.faults)
    end
    b.nextBirth=math.max(b.nextBirth or 0,now+0.15)
end
local function deploymentReady(pc,ps,st)
    local team=who(ps)
    if team~=1 and team~=2 then return end
    if not pc:IsDeploymentScreenVisible() or ps.PlayingState~=0 or (ps.LastPawnRestartTime or 0)~=0 then return end
    if not obj(ps:GetPlatoon()) or obj(pc:K2_GetPawn()) then return end
    local ack=pc.AcknowledgedPawn
    if obj(ack) and not kind(ack,"/Script/Engine.SpectatorPawn") and not short(ack):match("^ShooterSpectatorPawn_%d+$") then return end
    local h=pc:GetHUD()
    local shell=obj(h) and h.m_deploymentScreen
    local pane=obj(shell) and shell.DEPLOYMENT
    if not obj(pane) or pane.PlayerTeam~=team or pane.Player_Deploying or not obj(pane.DeploymentMap) then return end
    if not obj(pane.DeploymentMap.IconPanel) or nitems(st.RegisteredSpawns,512)<2 then return end
    return team
end
local function hideMarkerName(b,w)
    local t=w.PlayerNameText
    if liveObj(b,t) then
        if t:GetVisibility()~=1 then t:SetVisibility(1) end
        return true
    end
    return false
end
local function hideIndicatorsInWidgetTree(b,root,depth)
    if not liveObj(b,root) or depth>2 then return 0 end
    if kind(root,"/Script/HLL.HLLPlayerIndicator") then
        local wk=id(root)
        if wk and not b.hiddenMarkers[wk] then
            local okH,done=pcall(hideMarkerName,b,root)
            if okH and done then b.hiddenMarkers[wk]=true end
        end
        return 1
    end
    local found=0
    if kind(root,"/Script/UMG.PanelWidget") then
        local okN,cnt=pcall(function() return root:GetChildrenCount() end)
        if okN and type(cnt)=="number" and cnt>0 then
            for i=0,math.min(256,cnt)-1 do
                local okC,ch=pcall(function() return root:GetChildAt(i) end)
                if okC and liveObj(b,ch) then
                    found=found+hideIndicatorsInWidgetTree(b,ch,depth+1)
                end
            end
        end
    elseif kind(root,"/Script/UMG.ContentWidget") then
        local okC,ch=pcall(function() return root:GetContent() end)
        if okC and liveObj(b,ch) then
            found=found+hideIndicatorsInWidgetTree(b,ch,depth+1)
        end
    end
    return found
end
local function hideFriendlyMarkerNames(b,now)
    local fb=b.friendlyBirths or 0
    if fb<=0 or fb==b.lastMarkerBirths or now<(b.markerScan or 0) then return end
    b.hiddenMarkers=b.hiddenMarkers or {}
    local n=0
    -- 1. Zero-FindAllOf direct HUD panel walk (O(#friendlyBots), <0.05ms):
    local hud=obj(b.pc) and read(function() return b.pc:GetHUD() end) or nil
    local hw=obj(hud) and read(function() return hud.m_hudWidget end) or nil
    if liveObj(b,hw) then
        local p1=read(function() return hw.WorldWidgetPanel end)
        local p2=read(function() return hw.WorldWidgetPanel_Toggleable end)
        if liveObj(b,p1) then n=n+hideIndicatorsInWidgetTree(b,p1,0) end
        if liveObj(b,p2) then n=n+hideIndicatorsInWidgetTree(b,p2,0) end
        if n==0 then
            pcall(function()
                local active=hw.ActiveIndicatorWidgets
                if active and active.ForEach then
                    active:ForEach(function(_,val)
                        local w=read(function() return val:get() end)
                        if liveObj(b,w) and kind(w,"/Script/HLL.HLLPlayerIndicator") then
                            n=n+1
                            local wk=id(w)
                            if wk and not b.hiddenMarkers[wk] then
                                local okH,done=pcall(hideMarkerName,b,w)
                                if okH and done then b.hiddenMarkers[wk]=true end
                            end
                        end
                    end)
                end
            end)
        end
    end
    if n>0 then
        b.lastMarkerBirths=fb
        b.markerScan=now+2.5
        b.markerDirectWorks=true
        if n~=b.markerCount then
            b.markerCount=n
            note("friendly overhead markers="..n.." (names hidden via HUD)")
        end
        return
    end
    -- 2. At-most-once fallback after initial friendly wave settles (NEVER repeated 32s FindAllOf scans!)
    if not b.markerOneShotDone and not b.markerDirectWorks then
        local wantF=(b.opt and b.opt.Friendly) or 1
        local settled=(fb>=math.max(1,math.min(wantF,6))) and (now>=(b.mapStartAt or now)+5.0)
        if settled then
            b.markerOneShotDone=true
            b.lastMarkerBirths=fb
            local okF,list=pcall(FindAllOf,"HLLPlayerIndicator")
            if okF and list then
                for _,w in ipairs(list) do
                    if obj(w) then
                        n=n+1
                        local wk=id(w)
                        if wk and not b.hiddenMarkers[wk] and liveObj(b,w) then
                            local okH,done=pcall(hideMarkerName,b,w)
                            if okH and done then b.hiddenMarkers[wk]=true end
                        end
                    end
                end
            end
            if n~=b.markerCount then
                b.markerCount=n
                note("friendly overhead markers="..n.." (names hidden once)")
            end
        else
            b.markerScan=now+1.5
        end
    else
        b.lastMarkerBirths=fb
        b.markerScan=now+4.0
    end
end
local function _setBotIndicatorWanted(p,show)
    local pi=p.PlayerIndicator
    if obj(pi) and pi.bWantsIndicator~=show then pi.bWantsIndicator=show end
    local mi=p.MedicIndicator
    if obj(mi) and mi.bWantsIndicator~=show then mi.bWantsIndicator=show end
end
local function updateFarMarkerCull(b,now)
    if now<(b.farMarkerAt or 0) then return end
    b.farMarkerAt=now+1.0
    local enabled=(b.opt and b.opt.PerfFarMarkerCull==1)
    if not enabled or not b.here then
        if b.anyFarMarkerHidden then
            for _,u in ipairs(b.slots) do
                if u.farMarkerHidden then
                    u.farMarkerHidden=false
                    if u.alive and u.team==b.side and obj(u.pawn) then
                        pcall(_setBotIndicatorWanted,u.pawn,true)
                    end
                end
            end
            b.anyFarMarkerHidden=false
        end
        return
    end
    local anyHidden=false
    local here=b.here
    for _,u in ipairs(b.slots) do
        if u.enabled and u.alive and u.team==b.side and obj(u.pawn) then
            local pos=u.pos
            local d=pos and dist(here,pos) or 0
            local wantHide=u.farMarkerHidden and (d>7600) or (d>8000)
            if wantHide then anyHidden=true end
            if u.farMarkerHidden~=wantHide then
                u.farMarkerHidden=wantHide
                pcall(_setBotIndicatorWanted,u.pawn,not wantHide)
            end
        end
    end
    b.anyFarMarkerHidden=anyHidden
end
local function prewarmStep(b)
    local q=b.prewarmQueue
    if not q then return end
    local idx=b.prewarmIdx or 1
    if idx>#q then b.prewarmQueue=nil; return end
    local t0=(os and os.clock) and os.clock() or 0
    local loaded=0
    while idx<=#q and loaded<2 do
        local item=q[idx]
        idx=idx+1
        if item and item.path then
            pcall(ref,b,item.path,item.isClass)
        end
        loaded=loaded+1
        if os and os.clock and (os.clock()-t0)>0.003 then break end
    end
    b.prewarmIdx=idx
    if idx>#q then b.prewarmQueue=nil end
end
local function checkUnitDeath(b,unit,st,now)
    local p=unit.pawn
    if not liveObj(b,p) then
        Ops.hit(b,unit,now)
        if checkHealth(b,unit,now) then fallen(b,unit,st,now) end
        return
    end
    local hs=p:GetHealthState()
    local hp=p:GetCurrentHealth()
    if hs~=2 or hp~=unit.lifeHUD.last then
        Ops.hit(b,unit,now,hs,hp)
        if checkHealth(b,unit,now,hs,hp) then fallen(b,unit,st,now) end
    end
end
-- Fast Burst & 5.0s Wave Bot Spawner (decoupled from LocalUnits.tick's 0.09s throttle):
--   * Runs on the 33ms update() loop with a strict <= 20ms wall-clock budget (up to 4 bots/tick).
--   * Initial fill / budget raise (any enabled s.life==0 ready) or waiting>=8: immediate burst (~50-80 bots/s).
--   * Mid-match steady-state combat respawns: crisp 5.0s reinforcement wave (5 full seconds of 0 Lua spawn work,
--     then rapid 1-3 tick flush of all due slots).
--   * Adaptive brake ONLY if a single birthMs > 30ms (capped at 0.15s, never 0.85s).
local function spawnStep(b,x,g,gm,st,pc,ps,hero,deployUI,deployed,now,tickStart,fastPath)
    if not b.opt or b.locked or b.foreign or #b.slots==0 then return end
    if now<=(b.lastSpawnTickNow or -1) then return end
    b.lastSpawnTickNow=now
    local wallNow=(os and os.clock) and os.clock() or now
    tickStart=tickStart or wallNow
    if now<(b.nextBirth or 0) or wallNow<(b.nextBirthWall or 0) then return end
    local missingPlayer=ps.PlayingState==2 and not obj(hero) and not deployUI
    if missingPlayer then return end
    -- Pure-Lua scan of slots FIRST (0 UE4 reflection calls during the 5.0s quiet window!)
    local liveTeam={0,0}
    local wantTeam={0,0}
    local waitingFresh,waitingRespawn,waitingFallback=0,0,0
    local fb1=b.director and b.director.teams and b.director.teams[1] and now<(b.director.teams[1].fallbackUntil or 0)
    local fb2=b.director and b.director.teams and b.director.teams[2] and now<(b.director.teams[2].fallbackUntil or 0)
    for _,s in ipairs(b.slots) do
        if s.enabled and not s.pendingRetire then
            local t=s.team
            wantTeam[t]=wantTeam[t]+1
            if s.alive then
                liveTeam[t]=liveTeam[t]+1
            elseif s.nextLife<=now then
                if s.life==0 then waitingFresh=waitingFresh+1
                else
                    waitingRespawn=waitingRespawn+1
                    if (t==1 and fb1) or (t==2 and fb2) then waitingFallback=waitingFallback+1 end
                end
            end
        end
    end
    local waiting=waitingFresh+waitingRespawn
    if waiting==0 then
        if b.waveActive or b.spawnedSinceQuiet then
            b.waveActive=false
            b.spawnedSinceQuiet=false
            b.nextWaveAt=now+5.0
        end
        return
    end
    local isBurst=(waitingFresh>0) or (waiting>=8) or (waitingFallback>0)
    if not isBurst then
        if not b.waveActive then
            if now<(b.nextWaveAt or 0) then return end
            b.waveActive=true
        end
    end
    -- Only now (when we actually have bots to spawn this tick) verify match state/alone & refresh world handles.
    if str(gm:GetMatchState())~="InProgress" then return end
    if fastPath then
        if not alone(x,st) then
            b.foreign=true;freeze(b,"not a one-human local match");return
        end
        b.queries=0;b.gm=gm;b.state=st;b.game=g;b.pc=pc
        b.hero=deployed and hero or nil
        b.here=deployed and loc(hero) or nil
        b.humanSide=deployed and who(ps) or 0
    end
    local TICK_BUDGET_MS=20.0
    -- Initial match fill & post-loss defender fallback waves stay brisk (4/tick); steady-state respawns drip-feed max 2/tick!
    local MAX_BOTS_PER_TICK=(waitingFresh>0 or waitingFallback>0) and 4 or 2
    local function selectNextBot()
        local readyFresh={nil,nil}
        local readyDue={nil,nil}
        for _,s in ipairs(b.slots) do
            if s.enabled and not s.pendingRetire and not s.alive and s.nextLife<=now then
                local t=s.team
                if s.life==0 then
                    if not readyFresh[t] or s.ord<readyFresh[t].ord then readyFresh[t]=s end
                else
                    if not readyDue[t] or s.nextLife<readyDue[t].nextLife then readyDue[t]=s end
                end
            end
        end
        local cand1=readyFresh[1] or readyDue[1]
        local cand2=readyFresh[2] or readyDue[2]
        if cand1 and cand2 then
            local r1=liveTeam[1]/math.max(1,wantTeam[1])
            local r2=liveTeam[2]/math.max(1,wantTeam[2])
            if math.abs(r1-r2)>0.01 then
                return (r1<r2) and cand1 or cand2
            end
            return (b.lastSpawnTeam==1) and cand2 or cand1
        end
        return cand1 or cand2
    end
    for spawnedThisTick=1,MAX_BOTS_PER_TICK do
        if spawnedThisTick>1 then
            if str(gm:GetMatchState())~="InProgress" then break end
            local loopNow=(os and os.clock) and os.clock() or tickStart
            local elapsedMs=(loopNow-tickStart)*1000
            local estMs=math.min(12.0,b.avgBirthMs or 6.0)
            if elapsedMs>=TICK_BUDGET_MS or (elapsedMs+estMs*0.85)>TICK_BUDGET_MS then break end
        end
        local bot=selectNextBot()
        if not bot then
            if b.waveActive or b.spawnedSinceQuiet then
                b.waveActive=false
                b.spawnedSinceQuiet=false
                b.nextWaveAt=now+5.0
            end
            break
        end
        local tBefore=(os and os.clock) and os.clock() or tickStart
        bot.stage="HQ"
        local spot=deployment(b,st,bot,b.here,now)
        b.nextSlot=bot.num
        b.lastSpawnTeam=bot.team
        if spot then
            local success,made=pcall(birth,b,bot,x,g,gm,st,spot,now)
            local tAfter=(os and os.clock) and os.clock() or tBefore
            local birthMs=(tAfter-tBefore)*1000
            b.avgBirthMs=b.avgBirthMs and (b.avgBirthMs*0.75+birthMs*0.25) or birthMs
            b.spawnedSinceQuiet=true
            if not success then
                isolate(b,bot,st,now,made)
                break
            elseif not made then
                once(bot,"busy",bot.tag.." spawn collision; retrying")
                break
            else
                liveTeam[bot.team]=liveTeam[bot.team]+1
            end
            -- Adaptive brake if birthMs > 30ms; steady-state respawns add gentle 0.15s spacing to prevent GR pileups!
            if birthMs>30 then
                local gap=math.min(0.18,0.04+(birthMs-30)*0.002)
                b.nextBirth=now+gap
                b.nextBirthWall=tAfter+gap
                break
            elseif waitingFresh==0 then
                local spGap=(waitingFallback>0) and 0.08 or 0.15
                b.nextBirth=now+spGap
                b.nextBirthWall=tAfter+spGap
            else
                b.nextBirth=0
                b.nextBirthWall=0
            end
        else
            local tAfter=(os and os.clock) and os.clock() or tBefore
            b.nextBirth=now+0.10
            b.nextBirthWall=tAfter+0.10
            bot.nextLife=now+3
            once(bot,"noHQ",bot.tag.." waiting for an open spawn with floor")
            break
        end
    end
end
local function run(x)
    if x~=session or not x.round or not x.listen or x.explorer or x.leaving or not x.active
        or x.active~=x.expected or not battleMap(x.active,x) or x.unitError then return end
    local b=x.units
    if b and b.locked then return end
    if not b then
        x.unitPoll=(x.unitPoll or 0)-1
        if x.unitPoll>0 then return end
        x.unitPoll=9
    end
    if not obj(x.gi) or level(x.gi)~=x.active then return end
    local g=gs()
    local gm,st=g:GetGameMode(x.gi),g:GetGameState(x.gi)
    if not obj(gm) or not obj(st) or gm.IsExplorer or str(gm:GetMatchState())~="InProgress" then return end
    if not kind(gm,"/Script/HLL.ShooterGameMode") or not kind(st,"/Script/HLL.ShooterGameState") then return end
    if b and b.world~=id(st) then return end
    local pc=g:GetPlayerController(x.gi,0)
    if not obj(pc) or not pc:IsLocalController() or not obj(pc.PlayerState) then return end
    local ps=pc.PlayerState
    local now=g:GetTimeSeconds(gm)
    local hero=pc:K2_GetPawn()
    local deployUI=pc:IsDeploymentScreenVisible()
    local deployed=ps.PlayingState==2 and not deployUI and same(hero,pc.AcknowledgedPawn)
        and healthy(hero) and obj(hero.CurrentWeapon)
    if b then
        if ps.bIsABot or ps.bOnlySpectator or ps.bIsInactive or b.human~=id(ps) then
            b.foreign=true;freeze(b,"not a one-human local match");return
        end
        x.rifleFrame=deployed and {hero=hero,pc=pc,now=now} or nil
        if now-b.lastSim<0.09 then
            -- Fast 33ms path: prewarm + burst/wave bot spawning (rest of LocalUnits.tick stays at 0.09s)
            if b.opt and now>(b.lastSpawnTickNow or -1) then
                local tickStart=(os and os.clock) and os.clock() or now
                if b.prewarmQueue then
                    prewarmStep(b)
                    local preMs=(((os and os.clock) and os.clock() or tickStart)-tickStart)*1000
                    if preMs>=15.0 then return end
                end
                spawnStep(b,x,g,gm,st,pc,ps,hero,deployUI,deployed,now,tickStart,true)
            end
            return
        end
    end
    if not alone(x,st) or ps.bIsABot or ps.bOnlySpectator or ps.bIsInactive or (b and b.human~=id(ps)) then
        if b then b.foreign=true;freeze(b,"not a one-human local match") end
        return
    end
    if not b then
        local lf=readLanIniFlags()
        if not x.finite then return end
        if not lf.multi and not same(st.PlayerArray[1],ps) then return end
        -- Start the whole battle (System GRs, bots, squads) as soon as the match is live and the human has a
        -- side - never wait for the human's first deployment.
        local ready=who(ps)
        if (ready~=1 and ready~=2) or nitems(st.RegisteredSpawns,512)<2 then
            x.deploymentReady=nil;x.deploymentSince=nil
            return
        end
        if ready~=x.deploymentReady then
            x.deploymentReady=ready;x.deploymentSince=now
            return
        end
        if now-(x.deploymentSince or now)<.5 then return end
        note("match live; starting native C++ AI battle immediately side="..ready..(deployed and " (deployed)" or " (on deploy screen)"))
        x.deploymentReady=nil;x.deploymentSince=nil
        setLeavingFlag(false)
        b=newSet(x,st,pc,now)
        if not b then return end
        b.sys=StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
        b.noHeight=not obj(b.sys)
        b.nativeFix=nativeFixActive()
        note("Solo infantry + vehicles. Native HLLBotFix active="..tostring(b.nativeFix))
        b.lastSim=now;b.nextSummary=now+10
    end
    if now<=b.lastSim then return end
    b.lastSim=now;b.queries=0;b.gm=gm
    b.hero=deployed and hero or nil
    b.here=deployed and loc(hero) or nil
    local liveSide=who(ps)
    b.humanSide=deployed and liveSide or 0
    x.rifleFrame=deployed and {hero=hero,pc=pc,now=now} or nil
    b.state=st;b.game=g;b.pc=pc
    b.mapStartAt=b.mapStartAt or now
    Ops.settings(b,now)
    -- LAN / PvE Multi-Human sync, Same-Team Lock & 1-for-1 Human-Replaces-AI balancing
    if (b.opt.LanEnabled==1 or b.opt.PvEServerMode==1) and now>=(b.nextLanSyncAt or 0) then
        b.nextLanSyncAt=now+0.5
        b.humanKeys={}
        b.humanPawns={}
        b.seenLanHumans=b.seenLanHumans or {}
        -- When FreeTeamSwitch=1 on an interactive ListenServer (PvEServerMode==0), NEVER override
        -- the local host's own team choice back to LanHumanTeam! Remote LAN friends follow the host's live team.
        local hostTeam=(liveSide==1 or liveSide==2) and liveSide or b.side
        local humanTeam
        if b.opt.PvEServerMode==1 then
            humanTeam=(b.opt.LanHumanTeam==1 or b.opt.LanHumanTeam==2) and b.opt.LanHumanTeam or b.side
        elseif b.opt.FreeTeamSwitch==1 then
            humanTeam=hostTeam
        else
            humanTeam=(b.opt.LanHumanTeam==1 or b.opt.LanHumanTeam==2) and b.opt.LanHumanTeam or hostTeam
        end
        local totalH=0
        local remoteByTeam={[1]=0,[2]=0}
        local pa=st.PlayerArray
        local pn=read(function() return pa:GetArrayNum() end,0) or 0
        for i=1,pn do
            local q=read(function() return pa[i] end)
            if obj(q) and not read(function() return q.bIsABot==true end,true)
                and not read(function() return q.bIsInactive==true end,false) then
                local isSpec=read(function() return q.bOnlySpectator==true end,false)
                totalH=totalH+1
                local qk=id(q)
                local isLocal=(qk~=nil and qk==b.human)
                if qk then
                    b.humanKeys[qk]=true
                    if not b.seenLanHumans[qk] and not isLocal then
                        b.seenLanHumans[qk]=true
                        local hname=read(function() return str(q:GetPlayerName()) end,"Client")
                        botFixLog(("[LAN-HOST] Remote human joined! name=%s team=%s totalHumans=%d forceSameTeam=%d humanTeam=%d replacesBot=%d"):format(
                            tostring(hname),tostring(who(q)),totalH,b.opt.LanForceSameTeam,humanTeam,b.opt.LanHumanReplacesBot))
                    end
                end
                local hp=read(function() return q.PawnPrivate end)
                if obj(hp) then local hpk=id(hp); if hpk then b.humanPawns[hpk]=true end end
                local effTeam=who(q)
                local enforceHost=(b.opt.PvEServerMode==1) or (b.opt.FreeTeamSwitch~=1)
                if b.opt.LanForceSameTeam==1 and (humanTeam==1 or humanTeam==2) and not isSpec and (not isLocal or enforceHost) then
                    if effTeam~=humanTeam then
                        pcall(function() q.RepPlayerInfo.PlayerTeam=humanTeam end)
                        local hname=read(function() return str(q:GetPlayerName()) end,"Player")
                        botFixLog(("[LAN-HOST] TeamLock assigned human=%s team %s -> %d (Humans+Bots vs All-Bots)"):format(
                            tostring(hname),tostring(effTeam),humanTeam))
                    end
                    effTeam=humanTeam
                end
                if not isLocal and not isSpec then
                    local slotTeam=(effTeam==1 or effTeam==2) and effTeam or humanTeam
                    if slotTeam==1 or slotTeam==2 then
                        remoteByTeam[slotTeam]=remoteByTeam[slotTeam]+1
                    end
                end
            end
        end
        b.lanHumanCount=totalH
        b.lanRemoteHumansByTeam=remoteByTeam
        local rhSig=(remoteByTeam[1] or 0)..":"..(remoteByTeam[2] or 0)..":"..(b.opt.LanHumanReplacesBot or 0)
        if b.lastLanRemoteSig~=rhSig then
            local hadPrev=(b.lastLanRemoteSig~=nil)
            b.lastLanRemoteSig=rhSig
            if hadPrev or (remoteByTeam[1] or 0)>0 or (remoteByTeam[2] or 0)>0 then
                botFixLog(("[LAN-PVE] HumanSlotBalance remoteHumans=(t1=%d,t2=%d) totalHumans=%d replacesBot=%d -> syncing AI budgets"):format(
                    remoteByTeam[1] or 0,remoteByTeam[2] or 0,totalH,b.opt.LanHumanReplacesBot or 0))
                Ops.syncBudgets(b,now)
            end
        end
    end
    -- Req 2 (FreeTeamSwitch): live-sync Lua team state, budgets, role/platoon, and friendly overhead markers
    if (liveSide==1 or liveSide==2) and liveSide~=b.side then
        local oldSide=b.side
        b.side=liveSide
        b.cmdPlatoon=nil
        b.forcedRole=nil
        b.humanPlatoon=nil
        if session and session.units==b then session.lastRole=nil end
        -- Clear stale cross-team platoon / role / faction LoadoutID on human PlayerState so joining & deploying on the new side works immediately!
        pcall(function()
            local curPl=ps:GetPlatoon()
            if obj(curPl) and curPl.Team~=liveSide then ps:SetPlatoon(nil) end
            if ps.PlayingState~=2 then
                ps:SetPlayerRole(0)
                ps.RepPlayerInfo.PlayerRole=0
                ps.RepPlayerInfo.LoadoutID=0
            end
        end)
        b.friendlyBirths=(b.friendlyBirths or 0)+1
        b.markerScan=0
        b.lastMarkerBirths=-1
        local tmplCls=liveSide==1 and gm.AxisPlayerPawnClass or gm.AlliesPlayerPawnClass
        local tmplSrc=obj(tmplCls) and tmplCls:GetCDO() or nil
        for _,u in ipairs(b.slots) do
            if u.alive and obj(u.pawn) then
                local wantInd=(u.team==liveSide) and not u.isTankCrew and u.roleId~=11 and u.roleId~=12
                u.farMarkerHidden=false
                for _,nm in ipairs({"PlayerIndicator","MedicIndicator","CriticalIndicator"}) do
                    read(function()
                        local dc=u.pawn[nm]
                        if obj(dc) then
                            if wantInd then
                                local sc=obj(tmplSrc) and tmplSrc[nm] or nil
                                if obj(sc) then
                                    local cls=sc.IndicatorClass
                                    if obj(cls) then dc.IndicatorClass=cls end
                                    dc.bAutoCreate=sc.bAutoCreate
                                    dc.bWantsIndicator=sc.bWantsIndicator
                                else
                                    dc.bAutoCreate=true
                                    dc.bWantsIndicator=true
                                end
                            else
                                dc.bAutoCreate=false
                                dc.bWantsIndicator=false
                            end
                        end
                    end)
                end
            end
        end
        b.anyFarMarkerHidden=false
        note(("Human switched team: %d -> %d; refreshed budgets & friendly markers"):format(oldSide or 0,liveSide))
        botFixLog(("TeamSwitchSync: human side %d -> %d; cleared stale role/platoon, refreshed overhead markers"):format(oldSide or 0,liveSide))
        Ops.syncBudgets(b,now)
    end
    updateWorld(b,st,now)
    Ops.tick(b,now)
    if ModHost and ModHost.active then
        pcall(ModHost.tickAudioMuteAndHumanSync,st,gm,pc,now)
    end
    -- AutoTest-only developer calibration & visual audit hook (never active in normal gameplay)
    if (autoTestArmed or autoTestEnv) and not b._devProbeRan and (now-(b.mapStartAt or now))>=6.0 then
        local d=findBotFixDir()
        local tf=d and io and io.open and io.open(d.."run_dev_probe.txt","r") or nil
        if tf then
            local content=tf:read("*a") or "";tf:close()
            pcall(os.remove,d.."run_dev_probe.txt")
            b._devProbeRan=true
            local sp,od=content:match("([^\r\n]+)\r?\n([^\r\n]+)")
            if sp and od then pcall(function() dofile(sp).run(od) end) end
        end
    end
    pcall(ensureMapStartLog,b,now,false)
    if now>=(b.mapEndCheckAt or 0) then
        b.mapEndCheckAt=now+1.0
        pcall(checkAutoTestMapEnd,b,gm,st,now,"InProgress")
    end
    x.restorePosts=Posts.stop
    if not b.postsFailed then
        local ok,msg=pcall(Posts.tick,b,now)
        if not ok then
            pcall(Posts.stop,b)
            once(b,"postsFailed","construction stopped: "..tostring(msg):sub(-182))
        end
    end
    -- Friendly overhead markers: hide long "[BOT] ..." name text via direct HUD panel walk (zero 32s FindAllOf)
    if not deployUI then pcall(hideFriendlyMarkerNames,b,now) end
    -- Progressive active-faction asset pre-warming (1-2 assets/tick at match start)
    local spawnTickStart=(os and os.clock) and os.clock() or now
    local skipSpawnForPrewarm=false
    if b.prewarmQueue then
        prewarmStep(b)
        local preMs=(((os and os.clock) and os.clock() or spawnTickStart)-spawnTickStart)*1000
        if preMs>=15.0 then skipSpawnForPrewarm=true end
    end
    -- Optional far (>80m) friendly overhead marker cull (updates gently every ~1.0s)
    updateFarMarkerCull(b,now)
    -- Periodic dead-corpse compaction for st.Bots (keeps s.botRow intact, avoids st.Bots bloat)
    if now>=(b.botCompactAt or 0) then
        b.botCompactAt=now+15.0
        local bn=read(function() return nitems(st.Bots,16384) end,0)
        if bn>#b.slots+6 then pcall(compactDeadBots,b,st) end
    end
    if not skipSpawnForPrewarm then
        spawnStep(b,x,g,gm,st,pc,ps,hero,deployUI,deployed,now,spawnTickStart,false)
    end
    -- Staggered death detection (~3.7Hz across 3 round-robin batches; hoisted fn = zero closure churn)
    local nSlots=#b.slots
    if nSlots>0 then
        local batchIdx=(b.deathBatch or 0)%3
        b.deathBatch=batchIdx+1
        for i=batchIdx+1,nSlots,3 do
            local unit=b.slots[i]
            if unit and unit.alive and unit.lifeHUD then
                local ok,err=pcall(checkUnitDeath,b,unit,st,now)
                if not ok then isolate(b,unit,st,now,"damage check "..tostring(err)) end
            end
        end
    end
    if b.opt then Ops.board(b,now) end
    -- Keep ListenServer client bandwidth & GameState/MapReplicator priority high so 100 bots
    -- never starve HostSync, RemainingTime, or new bot channels on remote LAN/CloudHub clients!
    if now>=(b.nextHostNetTune or 0) then
        b.nextHostNetTune=now+4.0
        pcall(function()
            if (read(function() return st.NetPriority end,0) or 0)<10.0 then st.NetPriority=10.0 end
            if (read(function() return st.NetUpdateFrequency end,0) or 0)<10.0 then st.NetUpdateFrequency=10.0 end
            for _,nd in ipairs(FindAllOf("NetDriver") or {}) do
                if obj(nd) then
                    if (read(function() return nd.MaxClientRate end,0) or 0)<100000 then nd.MaxClientRate=100000 end
                    if (read(function() return nd.MaxInternetClientRate end,0) or 0)<100000 then nd.MaxInternetClientRate=100000 end
                end
            end
            for _,nc in ipairs(FindAllOf("NetConnection") or {}) do
                if obj(nc) and (read(function() return nc.CurrentNetSpeed end,0) or 0)<100000 then
                    nc.CurrentNetSpeed=100000
                end
            end
            for _,mr in ipairs(FindAllOf("HLLPlayerMapReplicator") or {}) do
                if obj(mr) and (read(function() return mr.NetPriority end,0) or 0)<8.0 then
                    mr.NetPriority=8.0
                end
            end
        end)
    end
    -- Ultra-light lifecycle watchdog (uniform check, squad registration, far redeploy)
    if #b.slots>0 then
        if b.turn>#b.slots then b.turn=1 end
        local budget=math.max(10,math.ceil(#b.slots/5))
        local updates=0
        for _=1,#b.slots do
            local bot=b.slots[b.turn]
            b.turn=b.turn%#b.slots+1
            if bot.alive and now>=bot.due then
                local ok,err=pcall(think,b,bot,st,now)
                if not ok then isolate(b,bot,st,now,"think "..tostring(err)) end
                updates=updates+1
                if updates>=budget then break end
            end
        end
    end
    if now<b.nextSummary and (b.full or b.births<(b.targetCount or 0)) then return end
    local counts={0,0}
    for _,bot in ipairs(b.slots) do
        if bot.alive then counts[bot.team]=counts[bot.team]+1 end
    end
    if now>=b.nextSummary or (not b.full and counts[1]+counts[2]==b.targetCount) then
        b.nextSummary=now+25
        b.full=counts[1]+counts[2]==b.targetCount
        note(("C++AI active Axis=%d Allies=%d births=%d farRedeploy=%d roster=%d deployed=%d bodies=%d"):format(
            counts[1],counts[2],b.births,b.farRedeploys or 0,nitems(st.PlayerArray),
            deployedCount(gm),nitems(st.Bots)))
    end
end
local function tick(x)
    watchMatch(x)
    if x.unitError then
        if x.handFrame then pcall(IdleHands.clear,x) end
        return
    end
    local ok,err=pcall(run,x)
    if not ok then
        x.unitError=true
        if x.handFrame then pcall(IdleHands.clear,x) end
        if x.units then freeze(x.units,err) else note("setup stopped: "..tostring(err):sub(1,460)) end
        return
    end
    local visual,issue=pcall(IdleHands.update,x)
    if not visual then
        pcall(IdleHands.clear,x)
        if x.units then once(x.units,"idleHandsError","FPP idle: "..tostring(issue):sub(-160)) end
    end
end
local function teardown(x,skipDestroy)
    pcall(updateHullCompass,nil,skipDestroy)
    if ModHost then pcall(ModHost.teardown,skipDestroy and "world_switch" or "teardown") end
    if not x then return end
    x.leaving=true
    x.rifleFrame=nil
    x.gear=nil
    x.restorePosts=nil
    x.restoreHands=nil
    if x.handFrame then
        if skipDestroy then x.handFrame=nil else pcall(IdleHands.clear,x) end
    end
    local b=x.units
    if not b then return end
    b.locked=true
    if b.dynWeather then b.dynWeather.active=false end
    pcall(write,"weather_vis.txt","1.00\n")
    if not skipDestroy then
        pcall(Posts.stop,b)
        local destroyedPS,destroyedAI,destroyedPawns,destroyedWrecks=0,0,0,0
        local seenPS,seenAI,seenPawn={},{},{}
        local curWorld=liveObj(b,b.state) and read(function() return b.state:GetWorld() end) or nil
        local function teardownPawn(p)
            if not liveObj(b,p) or not kind(p,"/Script/HLL.ShooterBot") then return end
            local k=id(p)
            if not k or seenPawn[k] then return end
            seenPawn[k]=true
            pcall(function() p:SetActorHiddenInGame(true);p:SetActorEnableCollision(false) end)
            pcall(function() p:K2_DestroyActor() end)
            destroyedPawns=destroyedPawns+1
        end
        local function teardownPS(ps)
            if not liveObj(b,ps) then return end
            local k=id(ps)
            if not k or k==b.human or seenPS[k] then return end
            seenPS[k]=true
            local pl=read(function() return ps:GetPlatoon() end)
            if obj(pl) then
                pcall(removeFromArray,pl.Members,ps)
                if read(function() return same(pl.Officer,ps) end,false) then
                    pcall(function() pl.Officer=nil end)
                end
            end
            if liveObj(b,b.state) then pcall(removeFromArray,b.state.PlayerArray,ps) end
            pcall(function() ps:K2_DestroyActor() end)
            destroyedPS=destroyedPS+1
        end
        local function teardownAI(ai,listed)
            if not liveObj(b,ai) or not kind(ai,"/Script/HLL.ShooterAIController") or kind(ai,"/Script/Engine.PlayerController") then return end
            local k=id(ai)
            if not k or seenAI[k] then return end
            seenAI[k]=true
            if listed then pcall(function() if listed:Contains(ai) then listed:Remove(ai) end end) end
            if liveObj(b,b.gm) then pcall(removeFromArray,b.gm.BotControllers,ai) end
            destroyAIController(ai)
            destroyedAI=destroyedAI+1
        end
        -- 0. Destroy tracked dead tank wrecks cleanly
        for wk,w in pairs(b.deadWrecks or {}) do
            if liveObj(b,w.actor) then
                pcall(function() w.actor:SetActorHiddenInGame(true);w.actor:SetActorEnableCollision(false) end)
                pcall(function() w.actor:K2_DestroyActor() end)
                destroyedWrecks=destroyedWrecks+1
            end
            b.deadWrecks[wk]=nil
        end
        local destroyedDynWrecks={}
        local wlWrecks=b.initialMapWrecks or {}
        for wk,w in pairs(b.dynamicWrecks or {}) do
            if liveObj(b,w.actor) and not wlWrecks[wk] then
                pcall(function() w.actor:SetActorHiddenInGame(true);w.actor:SetActorEnableCollision(false) end)
                pcall(function() w.actor:K2_DestroyActor() end)
                destroyedWrecks=destroyedWrecks+1
                destroyedDynWrecks[wk]=true
            end
            b.dynamicWrecks[wk]=nil
        end
        if b.initialMapWrecksScanned and obj(curWorld) then
            for _,clsName in ipairs({"HLLVehicleWreck","VehicleWreck"}) do
                for _,wa in ipairs(read(function() return FindAllOf(clsName) end,nil) or {}) do
                    if liveObj(b,wa) and read(function() return same(wa:GetWorld(),curWorld) end,false) then
                        local wk=id(wa)
                        if wk and not destroyedDynWrecks[wk] and not wlWrecks[wk] then
                            pcall(function() wa:SetActorHiddenInGame(true);wa:SetActorEnableCollision(false) end)
                            pcall(function() wa:K2_DestroyActor() end)
                            destroyedWrecks=destroyedWrecks+1
                            destroyedDynWrecks[wk]=true
                        end
                    end
                end
            end
        end
        local listed=liveObj(b,b.gm) and read(function() return b.gm.m_deployedPlayerControllers end) or nil
        -- 0b. Destroy all pooled retired AIControllers via SetLifeSpan(0.01)
        if b.aiPool then
            for t=1,2 do
                local pool=b.aiPool[t]
                if pool then
                    for i=#pool,1,-1 do
                        local ai=pool[i]
                        pool[i]=nil
                        if liveObj(b,ai) then
                            local aps=read(function() return ai.PlayerState end)
                            if liveObj(b,aps) and read(function() return aps.bIsABot==true end,false) then
                                teardownPS(aps)
                            end
                            teardownAI(ai,listed)
                        end
                    end
                end
            end
        end
        -- 1. Destroy tank crew bots ONLY (never touch tank actors!)
        for _,c in pairs(b.vehicles or {}) do
            if c and c.crew then
                for k,m in pairs(c.crew) do
                    if liveObj(b,m.ai) then
                        pcall(function() if obj(m.ai:K2_GetPawn()) then m.ai:UnPossess() end end)
                    end
                    teardownPawn(m.pawn)
                    teardownPS(m.ps)
                    teardownAI(m.ai,listed)
                    c.crew[k]=nil
                end
                c.crew=nil
            end
        end
        -- 2. Destroy infantry bot pawns, PlayerStates & AIControllers so seamless travel never carries bots to Map 2
        for _,s in ipairs(b.slots or {}) do
            if liveObj(b,s.ai) then
                pcall(function() if obj(s.ai:K2_GetPawn()) then s.ai:UnPossess() end end)
            end
            teardownPawn(s.pawn)
            teardownPS(s.ps)
            teardownAI(s.ai,listed)
        end
        -- 3. Sweep any remaining bot PlayerStates in GameState.PlayerArray (reverse order; never touch human!)
        if liveObj(b,b.state) then
            local pa=read(function() return b.state.PlayerArray end)
            local nPa=pa and read(function() return nitems(pa,16384) end,0) or 0
            for i=nPa,1,-1 do
                local q=read(function() return pa[i] end)
                if liveObj(b,q) and read(function() return q.bIsABot==true end,false) then
                    local own=read(function() return q:GetOwner() end)
                    teardownAI(own,listed)
                    teardownPS(q)
                end
            end
            pcall(compactDeadBots,b,b.state)
        end
        -- 4. Sweep any stray ShooterAIController actors in current world (deduplicated via seenPS/seenAI/seenPawn!)
        if obj(curWorld) then
            for _,ai in ipairs(read(function() return FindAllOf("ShooterAIController") end,nil) or {}) do
                if liveObj(b,ai) and read(function() return same(ai:GetWorld(),curWorld) end,false) then
                    pcall(function()
                        local p=ai:K2_GetPawn()
                        if obj(p) then ai:UnPossess() end
                        teardownPawn(p)
                    end)
                    local aps=read(function() return ai.PlayerState end)
                    if liveObj(b,aps) and read(function() return aps.bIsABot==true end,false) then
                        teardownPS(aps)
                    end
                    teardownAI(ai,listed)
                end
            end
        end
        if liveObj(b,b.state) then
            pcall(function() b.state.Bots:Empty() end)
            pcall(compactDeadBots,b,b.state)
        end
        if liveObj(b,b.gm) then
            pcall(function() b.gm.BotControllers:Empty() end)
        end
        local remPlayers=liveObj(b,b.state) and read(function() return b.state.PlayerArray:GetArrayNum() end,-1) or -1
        botFixLog(("Safe teardown (%s): destroyedPawns=%d destroyedPS=%d destroyedAI=%d destroyedWrecks=%d remainingPlayers=%d"):format(
            tostring(x.leaveReason or "teardown"),destroyedPawns,destroyedPS,destroyedAI,destroyedWrecks,remPlayers))
    end
    if b.slots then
        for _,s in ipairs(b.slots) do
            s.alive=false;s.enabled=false
            s.ai=nil;s.pawn=nil;s.ps=nil;s.weapon=nil;s.spawnedGun=nil
            s.lifeHUD=nil;s.hurtPending=nil;s.strideProbe=nil;s.farMarkerHidden=nil
        end
    end
    classCache={}
    b.clsBot=nil
    b.clsAI=nil
    b.clsPlatoon=nil
    b.aloneOkAt=nil
    b.nextWaveAt=nil
    b.waveActive=nil
    b.spawnedSinceQuiet=nil
    b.lastSpawnTickNow=nil
    b.avgBirthMs=nil
    b.surveyRequested=nil
    b.lastSeatOptSig=nil
    b.markerOneShotDone=nil
    b.markerDirectWorks=nil
    b.hiddenMarkers=nil
    b.slots={}
    b.roster={}
    b.aiPool={{},{}}
    b.sharedBBData=nil
    b.sharedEnemyKey=nil
    b.spawnCache=nil
    b.prewarmQueue=nil
    b.prewarmIdx=nil
    b.unitsByTeam={{},{}}
    b.sections={{},{}}
    b.teamSlots={0,0}
    b.vehicles={}
    b.pendingClearTanks=nil
    b.atLoadoutRes=nil
    b.deadWrecks=nil
    b.dynamicWrecks=nil
    b.initialMapWrecks=nil
    b.initialMapWrecksScanned=nil
    b.dynWreckScanAt=nil
    b.lastTankSpawns=nil
    b.seats={}
    b.scores={}
    b.classes={}
    b.pawnOwners={}
    b.rows={}
    b.objectives={}
    b.recent={}
    b.posts={}
    b.sysGRs={}
    b.sysProbe=nil
    b.sysNoAnchor=nil
    b.grDryCache=nil
    b.offAttackingTeam=nil
    b.grProx=nil
    b.grProxLog=nil
    b.flankGrJob=nil
    b.flankGrSeenSig=nil
    b.flankReqPollAt=nil
    b.waterVolumes=nil
    b.waterVolumesWorld=nil
    b.waterFileRev=nil
    b.waterSource=nil
    b.waterFileNextAt=nil
    b.waterFallbackNextAt=nil
    b.waterFallbackZeroLogged=nil
    b.waterAuditAt=nil
    b.waterAuditRev=nil
    b.grSiteIpc=nil
    b.targetDryGoal=nil
    b.preloadedLoadoutSig=nil
    b.mountUserWidgetCands=nil
    b.mountPropCache=nil
    b.director=nil
    b.freeItems=nil
    b.freeUpgrades=nil
    b.humanLife=nil
    b.personal=nil
    b.cmdPlatoon=nil
    b.assets=nil
    b.capSample=nil
    b.clogged=nil
    b.hero=nil
    b.state=nil
    b.gm=nil
    b.pc=nil
    b.sys=nil
    b.game=nil
    b.opt=nil
    x.units=nil
end
-- Decode HostSync 64 x 2-bit symbols from replicated AShooterGameState::AllowedCheatRoles
local function decodeClientHostSync(st)
    if not obj(st) then return nil end
    local okA,arr=pcall(function() return st.AllowedCheatRoles end)
    if not okA or not arr then return nil end
    local n=nitems(arr,256)
    if n<64 then return nil end
    local bytes={}
    for i=0,15 do
        local s0=tonumber(arr[i*4+1]) or 0
        local s1=tonumber(arr[i*4+2]) or 0
        local s2=tonumber(arr[i*4+3]) or 0
        local s3=tonumber(arr[i*4+4]) or 0
        bytes[i]=(s0&3)|((s1&3)<<2)|((s2&3)<<4)|((s3&3)<<6)
    end
    if bytes[0]~=0xA7 or bytes[1]~=0x5C or bytes[2]~=0x01 then return nil end
    local sum,xr=0x3D,0x5A
    for i=0,13 do
        sum=(sum+bytes[i])&0xFF
        xr=xr~bytes[i]
    end
    if bytes[14]~=sum or bytes[15]~=xr then return nil end
    local f1=bytes[3]&0x0F
    local f2=(bytes[3]>>4)&0x0F
    if f1>6 then f1=0 end
    if f2>6 then f2=0 end
    return {
        FactionTeam1=f1,
        FactionTeam2=f2,
        UniformMode=bytes[4]&0x03,
        BotHeadMode=(bytes[4]>>2)&0x0F,
        MapEnemyInfantry=(bytes[4]>>6)&1,
        MapEnemyVehicles=(bytes[4]>>7)&1,
        GerUniform=bytes[5]&0x0F,
        UsUniform=(bytes[5]>>4)&0x0F,
        RusUniform=bytes[6]&0x0F,
        GerHelmet=(bytes[6]>>4)&0x0F,
        UsHelmet=bytes[7]&0x0F,
        RusHelmet=(bytes[7]>>4)&0x0F,
        GbHelmet=bytes[8]&0x0F,
        DakHelmet=(bytes[8]>>4)&0x0F,
        GbDesertHelmet=bytes[9]&0x0F,
        MapEnemySpawns=(bytes[9]>>4)&1,
        FreeTeamSwitch=(bytes[9]>>5)&1,
        InstantFreeBuild=(bytes[9]>>6)&1,
        FreeSatchelPlace=(bytes[9]>>7)&1,
        PerfCorpse=bytes[10]&0x0F,
        PerfMapIconCull=(bytes[10]>>4)&1,
        PerfFarMarkerCull=(bytes[10]>>5)&1,
        LanForceSameTeam=(bytes[10]>>6)&1,
        FreeRoles=(bytes[10]>>7)&1,
        LanHumanTeam=bytes[11]&0x03,
        PlayerGod=(bytes[11]>>2)&1,
        PlayerTankGod=(bytes[11]>>3)&1,
        TankAmmo=(bytes[11]>>4)&0x03,
        AllowBombTankDestroyGR=(bytes[11]>>6)&1,
        ForbidAiAtWeapons=(bytes[11]>>7)&1,
        AiInfantryOnly=bytes[12]&1,
        LanHumanReplacesBot=(bytes[12]>>1)&1,
        FriendlyFire=(bytes[12]>>2)&0x03,
        ZombieTeam=(bytes[12]>>4)&0x03,
        TankBattleMode=(bytes[12]>>6)&1,
        FastVehicleRepair=(bytes[12]>>7)&1,
        seq=bytes[13],
    }
end

local function findClientHumanTemplateCdo(pc)
    local localPawn=read(function() return pc:K2_GetPawn() end)
    if obj(localPawn) and kind(localPawn,"/Script/HLL.ShooterCharacter") and not kind(localPawn,"/Script/HLL.ShooterBot") then
        local c=read(function() return localPawn:GetClass():GetCDO() end)
        if obj(c) then return c end
    end
    for _,chr in ipairs(FindAllOf("ShooterCharacter") or {}) do
        if obj(chr) and not kind(chr,"/Script/HLL.ShooterBot") then
            local c=read(function() return chr:GetClass():GetCDO() end)
            if obj(c) then return c end
        end
    end
    return nil
end

local function dressClientBot(cb,p,team,roleId,seedNum,localTeam,src)
    local proxy={team=team,roleId=roleId or 0,num=seedNum or 1}
    local outfit=Looks.plan(cb,proxy,cb.map)
    if not outfit then return false end
    local bodyPath=outfit.Uniform and outfit.Uniform[4] or nil
    local headPath=outfit.Head and outfit.Head[4] or nil
    local hatPath=outfit.Helmet and outfit.Helmet[4] or nil
    local uniformMesh=bodyPath and ref(cb,bodyPath) or nil
    local faceMesh=headPath and ref(cb,headPath) or nil
    local helmetMesh=hatPath and ref(cb,hatPath) or nil
    local defaultAnim=ref(cb,"/Game/HLL/Characters/Blueprints_V2/ABP_Rifleman_TPP_V2",true)
    local defaultPhys=ref(cb,"/Game/HLL/Characters/SK_Mesh/TPP/Cosmetic/Uniforms/V3/TPP_PhysicsAssetV3")

    local m=p.Mesh
    if not obj(m) then return false end
    local chosenBody=kind(uniformMesh,"/Script/Engine.SkeletalMesh") and uniformMesh
        or (obj(src) and obj(src.Mesh) and src.Mesh.SkeletalMesh or nil)
    if not obj(chosenBody) then return false end

    if not same(m.SkeletalMesh,chosenBody) then
        pcall(function() m:SetSkeletalMesh(chosenBody,false) end)
    end
    local wantAnim=(obj(src) and obj(src.Mesh) and obj(src.Mesh.AnimClass)) and src.Mesh.AnimClass or defaultAnim
    if obj(wantAnim) and not same(m.AnimClass,wantAnim) then
        pcall(function() m.AnimClass=wantAnim end)
    end
    -- Align body mesh transform & capsule feet height so bots never hover or sink on clients
    if obj(src) and obj(src.Mesh) then
        read(function()
            local rl=vec(src.Mesh.RelativeLocation)
            local rr=src.Mesh.RelativeRotation
            local sh=src.CapsuleComponent:GetUnscaledCapsuleHalfHeight()
            local bh=p.CapsuleComponent:GetUnscaledCapsuleHalfHeight()
            local dz=(type(sh)=="number" and type(bh)=="number" and math.abs(sh-bh)<80) and (sh-bh) or 0
            if rl and rr then
                m:K2_SetRelativeLocationAndRotation(v3(rl.X,rl.Y,rl.Z+dz),{Pitch=rr.Pitch,Yaw=rr.Yaw,Roll=rr.Roll},false,{},true)
            end
        end)
    else
        pcall(function()
            local bh=read(function() return p.CapsuleComponent:GetUnscaledCapsuleHalfHeight() end,88) or 88
            m:K2_SetRelativeLocationAndRotation(v3(0,0,-bh),{Pitch=0,Yaw=-90,Roll=0},false,{},true)
        end)
    end
    pcall(function()
        local phys=read(function() return m.PhysicsAssetOverride end)
            or read(function() return m.SkeletalMesh.PhysicsAsset end)
        if not obj(phys) and kind(defaultPhys,"/Script/Engine.PhysicsAsset") then
            m:SetPhysicsAsset(defaultPhys,true)
        end
    end)

    -- HeadMesh setup + MasterPose sync
    local hm=p.HeadMesh
    if obj(hm) then
        local chosenHead=kind(faceMesh,"/Script/Engine.SkeletalMesh") and faceMesh
            or (obj(src) and obj(src.HeadMesh) and src.HeadMesh.SkeletalMesh or nil)
        if obj(chosenHead) and not same(hm.SkeletalMesh,chosenHead) then
            pcall(function() hm:SetSkeletalMesh(chosenHead,false) end)
        end
        if obj(src) and obj(src.HeadMesh) then
            if obj(src.HeadMesh.AnimClass) and not same(hm.AnimClass,src.HeadMesh.AnimClass) then
                pcall(function() hm.AnimClass=src.HeadMesh.AnimClass end)
            end
            read(function()
                local rl=vec(src.HeadMesh.RelativeLocation)
                local rr=src.HeadMesh.RelativeRotation
                if rl and rr then
                    hm:K2_SetRelativeLocationAndRotation(rl,{Pitch=rr.Pitch,Yaw=rr.Yaw,Roll=rr.Roll},false,{},true)
                end
            end)
        else
            pcall(function() hm:SetMasterPoseComponent(m,true) end)
        end
    end

    -- Helmet setup + explicit socket attach (BeginPlay already ran before client dressing!)
    local hat=p.Helmet
    if obj(hat) then
        local chosenHat=kind(helmetMesh,"/Script/Engine.StaticMesh") and helmetMesh
            or (obj(src) and obj(src.Helmet) and src.Helmet.StaticMesh or nil)
        if obj(chosenHat) and not same(hat.StaticMesh,chosenHat) then
            pcall(function() hat:SetStaticMesh(chosenHat) end)
        end
        local sockName=(obj(src) and read(function() return src.HelmetAttachSocketName end)) or FName("head",1)
        pcall(function() p.HelmetAttachSocketName=sockName end)
        pcall(function()
            local curSock=str(hat:GetAttachSocketName())
            if curSock=="" or curSock=="None" then
                hat:K2_AttachToComponent(m,sockName,2,2,0,false)
            end
        end)
    end

    if obj(src) then
        read(function() if obj(src.StandingPoseMesh) then p.StandingPoseMesh=src.StandingPoseMesh end end)
        read(function() if obj(src.CrouchPoseMesh) then p.CrouchPoseMesh=src.CrouchPoseMesh end end)
        read(function() if obj(src.PronePoseMesh) then p.PronePoseMesh=src.PronePoseMesh end end)
        read(function() if obj(src.FallDamageCurve) then p.FallDamageCurve=src.FallDamageCurve end end)
        read(function() if obj(src.Suppression_SoundCurve) then p.Suppression_SoundCurve=src.Suppression_SoundCurve end end)
    end

    -- Friendly overhead indicators on client (enable for same-team non-tanker bots)
    local isTanker=(roleId==11 or roleId==12)
    local wantInd=(localTeam==1 or localTeam==2) and (team==localTeam) and not isTanker
    for _,nm in ipairs({"PlayerIndicator","MedicIndicator","CriticalIndicator"}) do
        read(function()
            local dc=p[nm]
            if obj(dc) then
                if wantInd then
                    local sc=obj(src) and src[nm] or nil
                    if obj(sc) then
                        if obj(sc.IndicatorClass) then dc.IndicatorClass=sc.IndicatorClass end
                        dc.bAutoCreate=sc.bAutoCreate
                        dc.bWantsIndicator=sc.bWantsIndicator
                    else
                        dc.bAutoCreate=true
                        dc.bWantsIndicator=true
                    end
                else
                    dc.bAutoCreate=false
                    dc.bWantsIndicator=false
                end
            end
        end)
    end

    -- Unhide actor + all 3P components and activate animation instance
    pcall(function()
        p:SetActorHiddenInGame(false)
        m:SetHiddenInGame(false,false); m:SetVisibility(true,false)
        m:SetOnlyOwnerSee(false); m:SetOwnerNoSee(false)
        if not obj(m:GetAnimInstance()) and obj(m.AnimClass) then m:SetAnimationMode(0) end
        pcall(refreshBotMesh,m,true)
        if obj(hm) then
            hm:SetHiddenInGame(false,false); hm:SetVisibility(true,false)
            hm:SetOnlyOwnerSee(false); hm:SetOwnerNoSee(false)
            pcall(refreshBotMesh,hm,true)
        end
        if obj(hat) then
            hat:SetHiddenInGame(false,false); hat:SetVisibility(true,false)
            hat:SetOnlyOwnerSee(false); hat:SetOwnerNoSee(false)
        end
        if obj(p.Mesh_1P) then p.Mesh_1P:SetHiddenInGame(true,false) end
    end)

    -- Re-attach CurrentWeapon onto the newly assigned skeleton & bind 3P WeaponTPPAnimationSet
    local w=read(function() return p.CurrentWeapon end)
    if obj(w) and kind(w,"/Script/HLL.ShooterWeapon") then
        pcall(function() p:OnRep_CurrentWeapon(nil) end)
        pcall(function()
            local anim=m:GetAnimInstance()
            if obj(anim) then
                local nativeSet=read(function() return w:GetTPPAnimationSet() end)
                if kind(nativeSet,"/Script/HLL.WeaponTPPAnimationSet") then
                    anim.AnimSet=nativeSet
                end
            end
            local gm3=w.Mesh3P
            if obj(gm3) then
                gm3:SetHiddenInGame(false,false); gm3:SetVisibility(true,false)
                pcall(refreshBotMesh,gm3,true)
            end
        end)
    end
    return obj(m.SkeletalMesh),short(m.SkeletalMesh),short(obj(hm) and hm.SkeletalMesh or nil),short(obj(hat) and hat.StaticMesh or nil),short(w)
end

local function tickClient(x)
    if not x or not x.client or not valid(x.gi) then return end
    local cur=level(x.gi)
    if type(cur)~="string" or #cur==0 or cur=="none" or cur:find("transition",1,true)
        or cur==x.home or cur=="mainmenu" or cur=="welcomescreen" then
        return
    end
    local clk=os.clock()
    if clk>=(x.nextClientNetTune or 0) then
        x.nextClientNetTune=clk+4.0
        pcall(function()
            for _,nd in ipairs(FindAllOf("NetDriver") or {}) do
                if obj(nd) then
                    if (read(function() return nd.MaxClientRate end,0) or 0)<100000 then nd.MaxClientRate=100000 end
                    if (read(function() return nd.MaxInternetClientRate end,0) or 0)<100000 then nd.MaxInternetClientRate=100000 end
                end
            end
            for _,nc in ipairs(FindAllOf("NetConnection") or {}) do
                if obj(nc) and (read(function() return nc.CurrentNetSpeed end,0) or 0)<100000 then
                    nc.CurrentNetSpeed=100000
                end
            end
        end)
    end
    if clk<(x.nextClientBotTick or 0) then return end
    x.nextClientBotTick=clk+0.12

    local g=gs()
    local st=valid(g) and g:GetGameState(x.gi) or nil
    local pc=valid(g) and g:GetPlayerController(x.gi,0) or nil
    if not valid(st) or not valid(pc) then return end

    if x.clientMap~=cur then
        x.clientMap=cur
        x.clientBots={}
        x.clientAssets={}
        x.clientSrcCdo=nil
        x.clientSyncSeq=nil
        x.clientPreloadSig=nil
        x.clientLocalTeam=nil
        x.clientLastDiag=0
        x.clientBotSampleLogs=0
    end

    local syncedOpt=decodeClientHostSync(st)
    if syncedOpt then
        local prevSeq=x.clientSyncSeq
        x.clientOpt=syncedOpt
        if prevSeq~=syncedOpt.seq then
            x.clientSyncSeq=syncedOpt.seq
            -- Re-dress all bots whenever host updates custom factions or uniform settings
            x.clientBots={}
            x.clientBotSampleLogs=0
            appendBotFixLog(("[LAN-CLIENT] HostSync received seq=%d f1=%d f2=%d um=%d gu=%d uu=%d ru=%d gh=%d uh=%d rh=%d bh=%d map=%d/%d/%d"):format(
                syncedOpt.seq,syncedOpt.FactionTeam1,syncedOpt.FactionTeam2,
                syncedOpt.UniformMode,syncedOpt.GerUniform,syncedOpt.UsUniform,syncedOpt.RusUniform,
                syncedOpt.GerHelmet,syncedOpt.UsHelmet,syncedOpt.RusHelmet,syncedOpt.BotHeadMode,
                syncedOpt.MapEnemyInfantry,syncedOpt.MapEnemyVehicles,syncedOpt.MapEnemySpawns))
            if (syncedOpt.FactionTeam1>0 or syncedOpt.FactionTeam2>0) then
                local preSig=cur..":"..syncedOpt.FactionTeam1..":"..syncedOpt.FactionTeam2
                if x.clientPreloadSig~=preSig then
                    x.clientPreloadSig=preSig
                    pcall(preloadTargetFactionLoadouts,{map=cur,opt=syncedOpt,assets=x.clientAssets},cur)
                end
            end
        end
    end

    local cb={
        map=cur,
        opt=x.clientOpt or {FactionTeam1=0,FactionTeam2=0,UniformMode=0,BotHeadMode=0},
        assets=x.clientAssets,
    }
    local ps=read(function() return pc.PlayerState end)
    local localTeam=(obj(ps) and read(function() return ps.RepPlayerInfo.PlayerTeam end,0)) or 0
    if localTeam~=x.clientLocalTeam and (localTeam==1 or localTeam==2) then
        x.clientLocalTeam=localTeam
        -- Refresh friendly/enemy overhead indicators when local client picks or switches team
        for _,rec in pairs(x.clientBots) do rec.indDone=false end
    end

    if not obj(x.clientSrcCdo) then
        local foundSrc=findClientHumanTemplateCdo(pc)
        if obj(foundSrc) then
            x.clientSrcCdo=foundSrc
            -- Upgrade bots that were dressed before a human pawn CDO was available (for PlayerIndicator/PoseMesh)
            for _,rec in pairs(x.clientBots) do
                if not rec.hadSrc then rec.dressed=false end
            end
        end
    end
    local src=obj(x.clientSrcCdo) and x.clientSrcCdo or nil

    -- Index PlayerState by PawnPrivate once per tick as fallback when APawn.PlayerState lags on client
    local psByPawn={}
    pcall(function()
        local pa=st.PlayerArray
        local n=pa:GetArrayNum()
        for i=1,n do
            local q=pa[i]
            if obj(q) then
                local pp=q.PawnPrivate
                if obj(pp) then
                    local pk=id(pp)
                    if pk then psByPawn[pk]=q end
                end
            end
        end
    end)

    local allBots=FindAllOf("ShooterBot") or {}
    local liveKeys={}
    local totalBots,t1Bots,t2Bots,noTeamBots,dressedCount,meshOk,weapOk,newlyDressed,dressBudget=0,0,0,0,0,0,0,0,8
    for _,p in ipairs(allBots) do
        if obj(p) and read(function() return p.bActorIsBeingDestroyed end,false)~=true then
            local k=id(p)
            if k then
                totalBots=totalBots+1
                liveKeys[k]=true
                local rec=x.clientBots[k]
                if not rec then rec={}; x.clientBots[k]=rec end

                local bps=read(function() return p.PlayerState end)
                if not obj(bps) then bps=psByPawn[k] end
                local team=(obj(bps) and read(function() return bps.RepPlayerInfo.PlayerTeam end,0)) or 0
                if team~=1 and team~=2 then
                    team=read(function() return p.m_BackupTeam end,0) or 0
                end
                if team==1 then t1Bots=t1Bots+1
                elseif team==2 then t2Bots=t2Bots+1
                else noTeamBots=noTeamBots+1 end
                local roleId=(obj(bps) and read(function() return bps.RepPlayerInfo.PlayerRole end,0)) or 0
                local pid=(obj(bps) and read(function() return bps.PlayerId end,0)) or 0
                local seedNum=(pid>=60000) and (pid-60000) or ((totalBots%160)+1)

                local curMesh=read(function() return p.Mesh and p.Mesh.SkeletalMesh end)
                local needDress=(team==1 or team==2) and (
                    not rec.dressed or not obj(curMesh) or rec.team~=team or rec.roleId~=roleId or
                    (obj(src) and not rec.hadSrc))
                if needDress and dressBudget>0 and clk>=(rec.nextTryAt or 0) then
                    dressBudget=dressBudget-1
                    local okD,resD,bNm,hNm,htNm,wNm=pcall(dressClientBot,cb,p,team,roleId,seedNum,localTeam,src)
                    if okD and resD then
                        rec.dressed=true
                        rec.team=team
                        rec.roleId=roleId
                        rec.hadSrc=obj(src)
                        rec.indDone=true
                        rec.nextTryAt=0
                        rec.weapId=id(read(function() return p.CurrentWeapon end))
                        newlyDressed=newlyDressed+1
                        if (x.clientBotSampleLogs or 0)<6 then
                            x.clientBotSampleLogs=(x.clientBotSampleLogs or 0)+1
                            appendBotFixLog(("[LAN-CLIENT-BOT] #%d team=%d role=%d body=%s head=%s hat=%s weap=%s"):format(
                                x.clientBotSampleLogs,team,roleId,tostring(bNm),tostring(hNm),tostring(htNm),tostring(wNm)))
                        end
                    else
                        rec.nextTryAt=clk+1.5
                    end
                elseif rec.dressed then
                    -- Keep weapon attachment & 3P anim set synced when bot equips or switches weapons
                    local w=read(function() return p.CurrentWeapon end)
                    local wid=id(w)
                    if wid and wid~=rec.weapId and kind(w,"/Script/HLL.ShooterWeapon") then
                        rec.weapId=wid
                        pcall(function() p:OnRep_CurrentWeapon(nil) end)
                        pcall(function()
                            local anim=p.Mesh and p.Mesh:GetAnimInstance()
                            if obj(anim) then
                                local ns=read(function() return w:GetTPPAnimationSet() end)
                                if kind(ns,"/Script/HLL.WeaponTPPAnimationSet") then anim.AnimSet=ns end
                            end
                            local gm3=w.Mesh3P
                            if obj(gm3) then
                                gm3:SetHiddenInGame(false,false); gm3:SetVisibility(true,false)
                                pcall(refreshBotMesh,gm3,true)
                            end
                        end)
                    end
                    -- Refresh overhead indicators if local player switched teams
                    if not rec.indDone and (localTeam==1 or localTeam==2) then
                        rec.indDone=true
                        local isTanker=(roleId==11 or roleId==12)
                        local wantInd=(team==localTeam) and not isTanker
                        for _,nm in ipairs({"PlayerIndicator","MedicIndicator","CriticalIndicator"}) do
                            read(function()
                                local dc=p[nm]
                                if obj(dc) then
                                    if wantInd then
                                        local sc=obj(src) and src[nm] or nil
                                        if obj(sc) then
                                            if obj(sc.IndicatorClass) then dc.IndicatorClass=sc.IndicatorClass end
                                            dc.bAutoCreate=sc.bAutoCreate
                                            dc.bWantsIndicator=sc.bWantsIndicator
                                        else
                                            dc.bAutoCreate=true; dc.bWantsIndicator=true
                                        end
                                    else
                                        dc.bAutoCreate=false; dc.bWantsIndicator=false
                                    end
                                end
                            end)
                        end
                    end
                end
                if rec.dressed then dressedCount=dressedCount+1 end
                if obj(read(function() return p.Mesh and p.Mesh.SkeletalMesh end)) then meshOk=meshOk+1 end
                if obj(read(function() return p.CurrentWeapon end)) then weapOk=weapOk+1 end
            end
        end
    end
    for k in pairs(x.clientBots) do
        if not liveKeys[k] then x.clientBots[k]=nil end
    end

    if (newlyDressed>0 and (x.clientLastDiag or 0)==0) or (clk-(x.clientLastDiag or 0)>=8.0) then
        x.clientLastDiag=clk
        local mdPlayers=#(FindAllOf("HLLMapData_Player") or {})
        local mdVehs=#(FindAllOf("HLLMapData_Vehicle") or {})
        local paCount=read(function() return st.PlayerArray:GetArrayNum() end,0) or 0
        appendBotFixLog(("[LAN-CLIENT-SYNC] map=%s localTeam=%d hostSync=%s(seq=%s f1=%d f2=%d um=%d) bots=%d(t1=%d t2=%d noT=%d) dressed=%d meshOk=%d weapOk=%d mapPlayers=%d mapVehs=%d playerArray=%d srcCdo=%s"):format(
            cur,localTeam,tostring(x.clientOpt~=nil),tostring(x.clientSyncSeq or "-"),
            cb.opt.FactionTeam1 or 0,cb.opt.FactionTeam2 or 0,cb.opt.UniformMode or 0,
            totalBots,t1Bots,t2Bots,noTeamBots,dressedCount,meshOk,weapOk,mdPlayers,mdVehs,paCount,short(src)))
        local lp=read(function() return pc:K2_GetPawn() end)
        if obj(lp) and kind(lp,"/Script/HLL.ShooterCharacter") and not kind(lp,"/Script/HLL.ShooterBot") then
            local b3=short(read(function() return lp.Mesh and lp.Mesh.SkeletalMesh end))
            local b1=short(read(function() return lp.Mesh_1P and lp.Mesh_1P.SkeletalMesh end))
            local hd=short(read(function() return lp.HeadMesh and lp.HeadMesh.SkeletalMesh end))
            local ht=short(read(function() return lp.Helmet and lp.Helmet.StaticMesh end))
            local wp=short(read(function() return lp.CurrentWeapon end))
            local lpos=read(function() return lp:K2_GetActorLocation() end)
            local nearCnt,minDist=0,999999
            if lpos then
                for _,bp in ipairs(allBots) do
                    if obj(bp) and read(function() return bp.bActorIsBeingDestroyed end,false)~=true
                        and obj(read(function() return bp.Mesh and bp.Mesh.SkeletalMesh end)) then
                        local bpos=read(function() return bp:K2_GetActorLocation() end)
                        if bpos and (math.abs(bpos.X)>1 or math.abs(bpos.Y)>1) then
                            local dx,dy=bpos.X-lpos.X,bpos.Y-lpos.Y
                            local dm=math.sqrt(dx*dx+dy*dy)*0.01
                            if dm<minDist then minDist=dm end
                            if dm<120 then nearCnt=nearCnt+1 end
                        end
                    end
                end
            end
            appendBotFixLog(("[LAN-CLIENT-PAWN] cls=%s body3P=%s body1P=%s head=%s hat=%s weap=%s nearBots120m=%d closestBot=%.1fm"):format(
                short(read(function() return lp:GetClass() end)),b3,b1,hd,ht,wp,nearCnt,minDist<99999 and minDist or -1))
        end
    end
end

teardownUnits=teardown
return {alone=alone,tick=tick,tickClient=tickClient,teardown=teardown,build=BUILD,looks=Looks,preloadLoadouts=preloadTargetFactionLoadouts}

end)()
local function requestLocalRole(key)
    local x=session
    if not x or x.leaving or not x.active or not valid(x.gi) or level(x.gi)~=x.active then return end
    local g=gs()
    local gm,st=g:GetGameMode(x.gi),g:GetGameState(x.gi)
    if not valid(gm) or not valid(st) or not LocalUnits.alone(x,st) then return end
    if x.round then
        if x.expected~=x.active or str(gm:GetMatchState())~="InProgress" then return end
    elseif x.round~=false or not gm.IsExplorer then return end
    local pc=g:GetPlayerController(x.gi,0)
    if not valid(pc) or not pc:IsLocalController() or not pc:IsDeploymentScreenVisible() then return end
    local ps,hud=pc.PlayerState,pc:GetHUD()
    if not valid(ps) or ps.PlayingState~=0 or ps.bIsABot or ps.bOnlySpectator or ps.bIsInactive
        or not valid(hud) or not hud.RoleSelectionEnabledOnDeploymentScreen then return end
    local screen=hud.m_deploymentScreen
    if not valid(screen) or not valid(screen.DEPLOYMENT) then return end
    local ui=screen.DEPLOYMENT
    local team=ui.PlayerTeam
    if ui.Player_Deploying or (team~=1 and team~=2) or ps.RepPlayerInfo.PlayerTeam~=team then return end
    local old=ps:GetPlayerRole()
    if not valid(ps:GetPlatoon()) and key~="ArmyCommander" then
        log("Role request ignored: join a unit first");return
    end
    local id=roleValue(key)
    if not id then log("Role not resolved: "..key);return end
    if old==id then return end
    -- Use the local game setter only. No fabricated inventory, unlock or authority.
    ps:SetPlayerRole(id)
    local actual=ps:GetPlayerRole()
    log("Role request side="..team.." from="..old.." requested="..key..":"..id.." readback="..actual)
    if actual==id then
        x.poll=0
        x.lastRole={team=team,id=id,key=key}
    end
end
-- The in-game selector is separate from the barracks/store. Only present local
-- level-gated choices; never alter cosmetic ownership, inventory or progression.
local LocalKit=(function()
local function ok(o) return o and o.IsValid and o:IsValid() end
local function attempt(f,default)
    local good,v=pcall(f)
    if good and v~=nil then return v end
    return default
end
local function button(o)
    if ok(o) and not o:GetIsEnabled() then o:SetIsEnabled(true) end
end
local function ordinary(handle)
    if not handle or not ok(handle.DataTable) then return end
    local key=str(handle.RowName)
    if not key or key=="" or key=="None" then return end
    local r=handle.DataTable:FindRow(key)
    if not r or r.bIsProxy or r.bOverride_UnlockDLCKeys then return end
    if r.Availability~=1 or r.DLCSets==nil or #r.DLCSets~=0 then return end
    if r.ProxyHandle and str(r.ProxyHandle.RowName)~="None" then return end
    return r
end
local function hasLevelOption(item)
    local r=ordinary(item.CosmeticItemHandle)
    if not r then return false end
    -- One explicit parent is allowed only when both rows describe ordinary
    -- progression. Don't infer eligibility from the variant's icon or name.
    if r.ParentHandle and str(r.ParentHandle.RowName)~="None" then
        local parent=ordinary(r.ParentHandle)
        if not parent or (parent.ParentHandle and str(parent.ParentHandle.RowName)~="None") then return false end
        if (parent.UnlockLevel or 0)<=0 and (parent.UnlockRoleLevel or 0)<=0 then return false end
    end
    return (r.UnlockLevel or 0)>0 or (r.UnlockRoleLevel or 0)>0
end
local function clearTint(it)
    -- The icon, the button and their parent all contribute to Slate's
    -- disabled appearance. Refreshing only the boolean leaves the cached
    -- disabled child grey on the deployment page.
    local white={R=1,G=1,B=1,A=1}
    for _,k in ipairs({"RootButton","ItemIcon"}) do
        local w=it[k]
        if ok(w) then
            button(w)
            attempt(function()w:SetRenderOpacity(1) end)
            attempt(function()w:SetColorAndOpacity(white) end)
        end
    end
    button(it)
    attempt(function()it:SetRenderOpacity(1) end)
    attempt(function()it:SetColorAndOpacity(white) end)
    attempt(function()
        local icon=it.ItemIcon
        if ok(icon) then icon:SetBrushTintColor({SpecifiedColor=white,ColorUseRule=0}) end
    end)
end
local function present(it,x)
    it.bIsUnlocked=true
    button(it);button(it.RootButton)
    -- The small and large widgets cache their style when initialized.
    -- Refresh the current row, not the full list, to preserve the selection.
    local changed=attempt(function()
        if it.UpdateStyle then it:UpdateStyle();return true end
        return false
    end,false)
    if not changed then
        attempt(function() it:K2_SetSelected(it.bIsSelected==true) end)
    end
    attempt(function() it:RefreshTooltip() end)
    attempt(function() if ok(it.LockIcon) then it.LockIcon:SetVisibility(1) end end)
    clearTint(it)
    if not x.styleReported then
        x.styleReported=true
        log(("LocalKit level appearance style=%s row=%s"):format(tostring(changed),tostring(str(it.CosmeticItemHandle.RowName))))
    end
end
local function visit(a,f)
    if not a then return end
    local n=a:GetArrayNum()
    if n<1 or n>420 then return end
    for i=1,n do local it=a[i];if ok(it) then f(it,i) end end
end
-- The grid can contain widgets not represented in the first ActiveItems
-- array (pooled rows / secondary head tiles). Traverse only this category.
local function eachTile(cat,f)
    local seen={}
    local function emit(it)
        local id=attempt(function()return it:GetFullName() end,it)
        if seen[id] then return end
        seen[id]=true
        f(it)
    end
    visit(cat.ActiveItems,emit)
    local grid=cat.ItemPanel
    if not ok(grid) then return end
    local budget=180
    local function walk(parent,depth)
        if budget<1 or depth>3 then return end
        local n=attempt(function() return parent:GetChildrenCount() end,0)
        for i=0,math.min(160,n)-1 do
            if budget<=0 then break end
            budget=budget-1
            local it=parent:GetChildAt(i)
            if ok(it) then
                if it:IsA("/Script/HLL.HLLUI_CosmeticItem") then
                    emit(it)
                elseif it:IsA("/Script/UMG.PanelWidget") then walk(it,depth+1) end
            end
        end
    end
    walk(grid,1)
end
local function counter(x,list,section,allowed,total)
    if total==0 or not section then return end
    local target=list.UnlockedText
    if not ok(target) then return end
    -- The original account counter counts hidden rows too. Keep its denominator;
    -- this number represents usable local tiles only, not account ownership.
    local old=attempt(function() return str(target:GetText()) end,"")
    local denom=tonumber(old:match("/%s*(%d+)")) or total
    if denom<total or denom>420 then denom=total end
    local new=("%d/%d 本局可选"):format(allowed,denom)
    if new~=old then
        txt(target,new)
        attempt(function()target:SetToolTipText(FText("点击选择本局装扮")) end)
        local k="shownCount"..section
        if x[k]~=new then
            x[k]=new
            log(("LocalKit counter %s %d/%d grid=%d"):format(section,allowed,denom,total))
        end
    end
end
-- Cosmetic lists are reconstructed whenever a preset, role or category changes.
-- Retain only plain row identifiers for this session; never keep widget handles.
local categories={"Uniform","Head","Helmet"}
local function presetKey(x,team,role,w)
    local n=attempt(function()return w.CurrentPreset end)
    if type(n)~="number" then n=0 end
    local effOpt=LocalUnits.looks.effectiveFactionOpt(x and x.units,team,x and x.active)
    return tostring(team)..":"..tostring(effOpt)..":"..tostring(role)..":"..tostring(n)
end
local function entry(it)
    return attempt(function()return str(it.CosmeticItemHandle.RowName) end,"")
end
local function choice(it,cat,x,team,role)
    local row=LocalUnits.looks.lookup(cat,entry(it),team,x.active,role,x.units)
    if not row then return end
    -- Re-check the active data table; don't trust a key reused after a game update.
    if row[6] then
        if not hasLevelOption(it) then return end
    else
        local r=it.CosmeticItemHandle.DataTable:FindRow(entry(it))
        if not r or r.bIsProxy or r.bOverride_UnlockDLCKeys or not r.DLCSets or #r.DLCSets~=0
            or (r.ProxyHandle and str(r.ProxyHandle.RowName)~="None")
            or (r.ParentHandle and str(r.ParentHandle.RowName)~="None")
            or not it.bIsUnlocked then return end
    end
    return row
end
local function selectStyle(it,on)
    if it.bIsSelected~=on then
        it.bIsSelected=on
        attempt(function() it:K2_SetSelected(on) end)
        attempt(function() it:UpdateStyle() end)
    end
    attempt(function()
        if ok(it.EquipedIndicator) then it.EquipedIndicator:SetVisibility(on and 3 or 1) end
    end)
end
local function preview(x,w,pick)
    local actor=attempt(function()return w.CosmeticPreviewActor end)
    local function isPreview(a)
        return attempt(function()
            return ok(a) and (a:IsA("/Script/HLL.HLLCosmeticCharacter") or a:IsA("/Script/HLL.HLLCosmeticCharacterRenderer"))
        end)
    end
    if not isPreview(actor) then actor=attempt(function()return actor:Get() end) end
    if not isPreview(actor) then
        local v=attempt(function()return gs():GetPlayerController(x.gi,0):GetViewTarget() end)
        if isPreview(v) then actor=v end
    end
    if not isPreview(actor) then
        if not x.noPreview then log("LocalKit preview model not exposed");x.noPreview=true end
        return
    end
    local n,report,changed=LocalUnits.looks.apply(actor,pick,x.localModels,true,true)
    if ModHost and ModHost.active and x and x.state then
        pcall(ModHost.stylePawn,x.state,actor,0,true)
    end
    if x.lastPreview~=report or changed>0 then
        log(("LocalKit preview rendered=%d updated=%d %s"):format(n,changed,report))
        x.lastPreview=report
    end
end
local function inspectPreset(x,w,team,now)
    local role=w.CurrentRole
    if not x.byRole[role] or not x.listen then return end
    local key=presetKey(x,team,role,w)
    local edge=x.gearPressed==true
    if x.presetKey~=key then
        x.nextKit=0;x.presetKey=key;x.lastPreview=nil;x.presetCheck=0;x.lastChoice=nil
    end
    x.presetPicks=x.presetPicks or {}
    x.rolePresets=x.rolePresets or {}
    x.localModels=x.localModels or {}
    local effOpt=LocalUnits.looks.effectiveFactionOpt(x and x.units,team,x and x.active)
    x.rolePresets[team..":"..effOpt..":"..role]=key
    local pick=x.presetPicks[key]
    if not edge and now<(x.presetCheck or 0) then return end
    x.presetCheck=now+.022
    local clicked,which
    for _,cat in ipairs(categories) do
        local list=w[cat.."Category"]
        if ok(list) then
            eachTile(list,function(it)
                local btn=it.RootButton
                local down=ok(btn) and attempt(function() return btn:IsPressed() end,false)
                if down or (edge and attempt(function()return it:IsHovered() or (ok(btn) and btn:IsHovered()) end,false)) then
                    if not clicked or down then clicked=it;which=cat end
                end
            end)
        end
    end
    if clicked then
        local stamp=key..":"..which..":"..entry(clicked)
        if stamp~=x.lastChoice or edge then
            x.lastChoice=stamp
            local row=choice(clicked,which,x,team,role)
            if row then
                if not clicked.bIsUnlocked then present(clicked,x) end
                pick=pick or {}
                pick[which]=row
                x.presetPicks[key]=pick;x.nextKit=0;x.appliedKit=nil
                log(("LocalKit preset=%s local %s=%s"):format(key,which,row[1]))
            elseif clicked.bIsUnlocked and pick then
                -- An already owned item outside our catalog stays entirely native.
                pick[which]=nil
            end
        end
    else x.lastChoice=nil end
    if not pick or not next(pick) then return end
    for _,cat in ipairs(categories) do
        local saved=pick[cat]
        local list=w[cat.."Category"]
        if saved and ok(list) then
            eachTile(list,function(it)
                local match=entry(it):lower()==saved[1]:lower()
                if match then
                    if not choice(it,cat,x,team,role) then pick[cat]=nil;return end
                    if not it.bIsUnlocked then present(it,x) end
                    selectStyle(it,true)
                elseif it.bIsSelected and it.bIsUnlocked then selectStyle(it,false) end
            end)
        end
    end
    -- Hover preview belongs to the game. Re-apply a local choice after the
    -- hover ends, or immediately after the user's deliberate click.
    if clicked or now>=(x.previewCheck or 0) then
        x.previewCheck=now+.44
        local good,msg=pcall(preview,x,w,pick)
        if not good and not x.previewError then log("LocalKit preview: "..tostring(msg):sub(-140));x.previewError=true end
    end
end
local function deployedPreset(x,pc,ps)
    if not x.rolePresets or not x.listen or ps.bIsABot or ps.bIsInactive or ps.bOnlySpectator then return end
    local p=pc:K2_GetPawn()
    if not ok(p) or not ok(pc.AcknowledgedPawn) or not ok(p.PlayerState) or p:GetHealthState()~=2
        or p:GetFullName()~=pc.AcknowledgedPawn:GetFullName() or p.PlayerState:GetFullName()~=ps:GetFullName()
        or not ok(p:GetController()) or p:GetController():GetFullName()~=pc:GetFullName() then return end
    local team,role=ps.RepPlayerInfo.PlayerTeam,ps:GetPlayerRole()
    local effOpt=LocalUnits.looks.effectiveFactionOpt(x and x.units,team,x and x.active)
    local key=x.rolePresets[team..":"..effOpt..":"..role]
    local pick=x.presetPicks[key]
    if not pick or not next(pick) then return end
    local stamp=p:GetFullName()..":"..key..":"..tostring(ps.LastPawnRestartTime)
    local record=x.appliedKit
    if not record or record.stamp~=stamp then
        record={stamp=stamp,checks=0};x.appliedKit=record
    end
    local now=gs():GetTimeSeconds(pc)
    if now<(record.again or 0) or record.checks>=3 or now-(ps.LastPawnRestartTime or 0)<.55 then return end
    record.again=now+1.35;record.checks=record.checks+1
    local n,report,changed=LocalUnits.looks.apply(p,pick,x.localModels,false,true)
    if ModHost and ModHost.active and x and x.state then
        pcall(ModHost.stylePawn,x.state,p,team,false)
    end
    log(("LocalKit deployed preset=%s rendered=%d corrected=%d %s"):format(key,n,changed,report))
end
local function wardrobe(w,x,team)
    local count,allowed,changed,fails=0,0,0,0
    local details={}
    local function list(cat,section)
        if not ok(cat) then return end
        local freeCount,total=0,0
        eachTile(cat,function(it)
            count=count+1
            total=total+1
            if it.bIsUnlocked then
                if section and LocalUnits.looks.lookup(section,entry(it),team,x.active,w.CurrentRole,x.units) then
                    button(it);button(it.RootButton)
                end
                allowed=allowed+1;freeCount=freeCount+1;return
            end
            local good,free=pcall(hasLevelOption,it)
            if not good then
                fails=fails+1
                if not x.cosErr then log("LocalKit metadata: "..tostring(free):sub(1,230));x.cosErr=true end
                return
            end
            if not free then return end
            if section and not LocalUnits.looks.lookup(section,entry(it),team,x.active,w.CurrentRole,x.units) then return end
            present(it,x)
            freeCount=freeCount+1
            changed=changed+1;allowed=allowed+1
        end)
        if section then
            details[#details+1]=section..":"..freeCount.."/"..total
            counter(x,cat,section,freeCount,total)
        end
    end
    for _,section in ipairs(categories) do list(w[section.."Category"],section) end
    list(w.WeaponSkinCategory);visit(w.WeaponSkinCategories,function(cat) list(cat) end)
    return ("items=%d available=%d new=%d unread=%d"):format(count,allowed,changed,fails).." "..table.concat(details," ")
end
local function activeKitSet(w)
    local validKits={}
    local pick
    if not ok(w.LoadoutSelector) then return validKits,nil end
    visit(w.LoadoutSelector.ActiveLoadouts,function(it)
        if type(it.LoadoutID)=="number" then
            validKits[it.LoadoutID]=true
            if it.bIsSelected and it.bIsUnlocked then pick=it.LoadoutID end
        end
    end)
    return validKits,pick
end
local function selectedKit(w)
    local _,pick=activeKitSet(w)
    return pick
end
local function rolePanel(hud)
    local ds=hud.m_deploymentScreen
    if ok(ds) and ok(ds.DEPLOYMENT) then
        local r=ds.DEPLOYMENT.DeployRoleSelection
        if ok(r) and r:IsA("/Script/HLL.HLLUI_RoleSelection_InGame") and r:IsVisible() then return r end
    end
    for _,w in ipairs(FindAllOf("WGT_DeployRoleSelection_V2_C") or {}) do
        if ok(w) and w:IsVisible() and (w:IsInViewport() or ok(w:GetParent())) then return w end
    end
end
local function indexRoles(x)
    if x.byRole then return end
    x.byRole={}
    for _,list in ipairs(roleGroups) do
        for _,key in ipairs(list) do
            local n=roleValue(key)
            if n~=nil then x.byRole[n]=key end
        end
    end
end
local function isCommanderRole(x,role)
    if type(role)~="number" then return false end
    if x.byRole and x.byRole[role]=="ArmyCommander" then return true end
    local cmd=x.commanderRoleId or roleValue("ArmyCommander")
    if cmd~=nil then x.commanderRoleId=cmd;return role==cmd end
    return false
end
local function refresh(x,w,ps)
    local count,loads,opened=0,0,0
    local team=ps.RepPlayerInfo.PlayerTeam
    local reported
    visit(w.AllRoleItems,function(row)
        if not x.byRole[row.Role] then return end
        count=count+1
        if row:IsA("/Script/HLL.HLLUI_AvailableRoleItem") then row.IsAvailable=true end
        button(row)
        local select=row.SelectButton
        if ok(select) then button(select) end
    end)
    local sel=w.LoadoutSelector
    if ok(sel) then
        visit(sel.ActiveLoadouts,function(it)
            loads=loads+1
            -- Only loadouts materialized by the current faction/role selector.
            local wasLocked=(it.bIsUnlocked~=true)
            if wasLocked then
                it.bIsUnlocked=true;opened=opened+1
            end
            button(it);button(it.RootButton)
            if ok(it.LockIcon) then attempt(function() it.LockIcon:SetVisibility(1) end) end
            if wasLocked then
                local styled=attempt(function()
                    if it.UpdateStyle then it:UpdateStyle();return true end
                    return false
                end,false)
                if not styled then
                    attempt(function() it:K2_SetSelected(it.bIsSelected==true) end)
                end
                attempt(function() if it.RefreshTooltip then it:RefreshTooltip() end end)
                clearTint(it)
            end
        end)
    end
    if x.byRole[w.CurrentRole] and ok(w.ConfirmButton) then
        button(w.ConfirmButton)
        if ok(w.ConfirmText) then txt(w.ConfirmText,"确认配备") end
    end
    local good,info=pcall(wardrobe,w,x,team)
    reported=good and info or ("wardrobe check "..tostring(info):sub(1,180))
    local message=("side=%s roles=%d current=%s actual=%s kits=%d new=%d %s"):format(
        tostring(team),count,tostring(w.CurrentRole),tostring(ps:GetPlayerRole()),loads,opened,reported)
    if x.kitReport~=message then x.kitReport=message;log("LocalKit "..message) end
end
local function apply(x,ps,w)
    local chosen=w.CurrentRole
    local key=x.byRole[chosen]
    if not key then return end
    local hasPlatoon=ok(ps:GetPlatoon())
    local actual=attempt(function() return ps:GetPlayerRole() end)
    local isCmd=isCommanderRole(x,chosen) or isCommanderRole(x,actual)
    if not hasPlatoon and not isCmd then return end
    local loadout=selectedKit(w)
    if actual~=chosen then
        if not hasPlatoon and not isCommanderRole(x,chosen) then return end
        requestLocalRole(key)
        actual=attempt(function() return ps:GetPlayerRole() end)
    end
    if actual~=chosen then return end
    if loadout and loadout>=0 and loadout<=254 then ps.RepPlayerInfo.LoadoutID=loadout end
    log(("LocalKit confirmed %s role=%s kit=%s"):format(key,tostring(ps:GetPlayerRole()),tostring(ps:GetLoadoutID())))
end
-- Read the native row the user actually clicked. An officer's unavailable
-- Confirm widget does not reliably forward clicks through the stock delegate.
-- Never infer a class from the default preview or mere cursor movement.
local function choose(x,ps,w,role,source)
    local key=x.byRole[role]
    if not key then return end
    if ps:GetPlayerRole()~=role then requestLocalRole(key) end
    if ps:GetPlayerRole()~=role then
        log(("LocalKit %s refused %s actual=%s"):format(source,key,tostring(ps:GetPlayerRole())))
        return
    end
    x.previewApplied=x.lastRole
    if w.CurrentRole~=role then
        local done,why=pcall(function() w:SetRole(role) end)
        if not done then log("LocalKit preview: "..tostring(why):sub(-150)) end
    end
    x.nextKit=0
    log(("LocalKit %s picked %s role=%s preview=%s"):format(source,key,tostring(ps:GetPlayerRole()),tostring(w.CurrentRole)))
end
local function press(x,w,ps,team,clicked)
    x.gearOpen=true
    local down,hover
    visit(w.AllRoleItems,function(row)
        if not x.byRole[row.Role] then return end
        local btn=row.SelectButton
        if ok(btn) and attempt(function() return btn:IsPressed() end,false) then down=row.Role end
        if clicked and attempt(function() return row:IsHovered() or (ok(btn) and btn:IsHovered()) end,false) then
            hover=row.Role
        end
    end)
    local role=down or hover
    if role and x.lastDown~=role then
        x.lastDown=role
        choose(x,ps,w,role,"row")
        return
    end
    if not role then x.lastDown=nil end
    if x.lastRole and x.lastRole~=x.previewApplied and x.lastRole.team==team and ps:GetPlayerRole()==x.lastRole.id then
        choose(x,ps,w,x.lastRole.id,"selection")
    end
end
local function sample(x,pc,hud,ps)
    x.gearOpen=nil
    if not x.round or x.explorer or ps.PlayingState~=0 or ps.bOnlySpectator or ps.bIsABot or ps.bIsInactive
        or not hud.RoleSelectionEnabledOnDeploymentScreen then return end
    local team=ps.RepPlayerInfo.PlayerTeam
    if team~=1 and team~=2 then return end
    local w=rolePanel(hud)
    if not ok(w) or w.bIsStore then
        x.pendingConfirm=nil;x.kitRoleKey=nil;x.lastObservedKit=nil;return
    end
    indexRoles(x)
    local hasPlatoon=ok(ps:GetPlatoon())
    local actualRole=attempt(function() return ps:GetPlayerRole() end)
    local isCmd=isCommanderRole(x,w.CurrentRole) or isCommanderRole(x,actualRole)
    if not hasPlatoon and not isCmd then
        x.pendingConfirm=nil;x.kitRoleKey=nil;x.lastObservedKit=nil;return
    end
    local now=gs():GetTimeSeconds(pc)
    pcall(LocalUnits.preloadLoadouts,x.units,x.active)
    local pass,why=pcall(inspectPreset,x,w,team,now)
    if not pass and not x.presetError then x.presetError=true;log("LocalKit preset: "..tostring(why):sub(-160)) end
    local clicked=x.gearPressed
    x.gearPressed=nil
    press(x,w,ps,team,clicked)
    if now>=(x.nextKit or 0) or x.shownRole~=w.CurrentRole then
        x.nextKit=now+.28;x.shownRole=w.CurrentRole
        refresh(x,w,ps)
    end
    local curRole=w.CurrentRole
    local curActual=attempt(function() return ps:GetPlayerRole() end)
    if curRole==curActual and x.byRole[curRole] and (hasPlatoon or isCommanderRole(x,curRole)) then
        local effOpt=LocalUnits.looks.effectiveFactionOpt(x.units,team,x.active)
        local rk=tostring(team)..":"..tostring(effOpt)..":"..tostring(curRole)
        local validKits,selKit=activeKitSet(w)
        local curKit=attempt(function() return ps:GetLoadoutID() end)
        if x.kitRoleKey~=rk then
            x.kitRoleKey=rk;x.lastObservedKit=selKit
            -- If custom faction switched and ps still holds an out-of-range old-faction LoadoutID, align to active UI kit!
            if selKit and selKit>=0 and selKit<=254 and curKit~=nil and next(validKits)~=nil and not validKits[curKit] then
                ps.RepPlayerInfo.LoadoutID=selKit
                log(("LocalKit custom-faction kit align %s role=%s kit=%s->%s"):format(
                    x.byRole[curRole],tostring(curRole),tostring(curKit),tostring(selKit)))
            end
        elseif selKit and selKit>=0 and selKit<=254 and selKit~=x.lastObservedKit then
            x.lastObservedKit=selKit
            if curKit~=selKit then
                ps.RepPlayerInfo.LoadoutID=selKit
                log(("LocalKit loadout sync %s role=%s kit=%s"):format(
                    x.byRole[curRole],tostring(ps:GetPlayerRole()),tostring(ps:GetLoadoutID())))
            end
        end
    else
        x.kitRoleKey=nil;x.lastObservedKit=nil
    end
    local confirm=w.ConfirmButton
    if ok(confirm) then
        local pressed=attempt(function() return confirm:IsPressed() end,false)
        local clickedConfirm=clicked and attempt(function() return confirm:IsHovered() end,false)
        if pressed or clickedConfirm then
            if not x.pendingConfirm or clickedConfirm then apply(x,ps,w);x.pendingConfirm=true end
        else x.pendingConfirm=nil end
    end
end
local function tick(x)
    if not x or x~=session or x.leaving or not x.round or x.explorer or not x.active or x.active~=x.expected
        or not ok(x.gi) or x.kitDisabled then return end
    x.kitPoll=(x.kitPoll or 0)-1;if x.kitPoll>0 then return end
    x.kitPoll=14
    x.gearOpen=nil
    if level(x.gi)~=x.active then return end
    local g=gs()
    local pc=g:GetPlayerController(x.gi,0)
    if not ok(pc) or not pc:IsLocalController() then return end
    if not pc:IsDeploymentScreenVisible() and not x.rolePresets then return end
    local gm,st=g:GetGameMode(x.gi),g:GetGameState(x.gi)
    if not ok(gm) or gm.IsExplorer or str(gm:GetMatchState())~="InProgress" or not ok(st) or not LocalUnits.alone(x,st) then return end
    local ps,hud=pc.PlayerState,pc:GetHUD()
    if not ok(ps) or not ok(hud) then return end
    if not pc:IsDeploymentScreenVisible() then
        x.gearPressed=nil;x.kitRoleKey=nil;x.lastObservedKit=nil;x.shownRole=nil
        if ps.PlayingState==2 then
            local okApply,msg=pcall(deployedPreset,x,pc,ps)
            if not okApply and not x.liveAppearanceError then
                log("LocalKit live appearance: "..tostring(msg):sub(-175));x.liveAppearanceError=true
            end
        end
        return
    end
    if ps.PlayingState~=0 then return end
    x.kitPoll=1
    local success,msg=pcall(sample,x,pc,hud,ps)
    if not success then
        x.kitPoll=33
        if x.kitError~=tostring(msg) then log("LocalKit inspection: "..tostring(msg));x.kitError=tostring(msg) end
    end
end
-- Only latch an event on the in-game equipment page; no synthetic key
-- events or clicks. The game-thread sampler rechecks the local session.
if Key and Key.LEFT_MOUSE_BUTTON and RegisterKeyBind then
    RegisterKeyBind(Key.LEFT_MOUSE_BUTTON,function()
        local x=session
        if x and x.gearOpen and not x.leaving and x.round and x.listen then x.gearPressed=true end
    end)
end
return {tick=tick}
end)()

-- In the local round TeamSelection can advance without updating PlayerState.
-- Follow changes only if this session set the previous team itself.
-- The game owns all map icons, roster rows, classes and spawning.
-- Only the user-selected warfare path runs this, inside the solo world,
-- match, and local-controller checks. Don't modify weapon data or counters.
local function finiteRound(x,pc)
    if x.finite then return end
    local ammo,clip=pc.bInfiniteAmmo,pc.bInfiniteClip
    -- Keep BOTH flags false so human magazine drains normally & requires real reloads;
    -- HLLBotFix C++ tops up ONLY CurrentAmmoInfo.CurrentAmmo (reserve ammo) natively.
    if ammo~=false then pc.bInfiniteAmmo=false end
    if clip~=false then pc.bInfiniteClip=false end
    x.finite=true
    log("Warfare local infiniteAmmo="..tostring(ammo).."->"..tostring(pc.bInfiniteAmmo)
        .." infiniteClip="..tostring(clip).."->"..tostring(pc.bInfiniteClip))
end

-- Short read-only observation window. No callbacks on fire; no retained game objects.
local function observeWarfare(x,g,pc)
    local ps=pc.PlayerState
    if not valid(ps) or ps.PlayingState~=2 or ps.bIsInactive or ps.bOnlySpectator or ps.bIsABot then return end
    local spawn=ps.LastPawnRestartTime
    if not spawn or spawn<=0 then return end
    local age=g:GetTimeSeconds(pc)-spawn
    if age<0 or age>90 then return end
    if x.traceSpawn~=spawn then x.traceSpawn=spawn;x.traceCount=0;x.traceLast=nil end
    if x.traceCount>=80 then return end
    x.poll=8
    local p,ack=pc:K2_GetPawn(),pc.AcknowledgedPawn
    if not valid(p) or not valid(ack) or not p:IsA("/Script/HLL.ShooterCharacter")
        or p:GetFullName()~=ack:GetFullName() then return end
    local w=p.CurrentWeapon
    if not valid(w) or not w:IsA("/Script/HLL.ShooterWeapon") then return end
    local function instance(m)
        if not valid(m) then return "absent" end
        local inst=m:GetAnimInstance()
        return valid(inst) and inst:GetFName():ToString() or "none"
    end
    local rounds=w.CurrentAmmoInfo
    local clips=w.CurrentClipInfo
    local active=table.concat({"weapon="..w:GetFName():ToString(),
        "ammo="..tostring(rounds and rounds.CurrentAmmo),
        "inWeapon="..tostring(clips and clips.CurrentAmmoInWeapon),
        "capacity="..tostring(w.WeaponConfig.AmmoPerClip),
        "arm="..instance(p.Mesh_1P),"gun="..instance(w.Mesh_1P),
        "slots="..tostring(w.MuzzleAudio:GetArrayNum())}," ")
    if active~=x.traceLast then
        x.traceLast=active;x.traceCount=x.traceCount+1
        log("Warfare state "..active)
    end
end


local function inspectLocal(x)
    if x~=session or not x.round or x.leaving or not x.active or x.active~=x.expected then return end
    x.poll=(x.poll or 0)-1
    if x.poll>0 then return end
    x.poll=4
    if not valid(x.gi) or level(x.gi)~=x.active then return end
    local g=gs()
    local gm=g:GetGameMode(x.gi)
    if not valid(gm) or gm.IsExplorer or str(gm:GetMatchState())~="InProgress" then return end
    local st=g:GetGameState(x.gi)
    if not valid(st) or not LocalUnits.alone(x,st) then return end
    local pc=g:GetPlayerController(x.gi,0)
    if not valid(pc) or not pc:IsLocalController() then return end
    if x.listen and not x.finite then safe(finiteRound,x,pc) end
    -- Ensure ModHost is synced from frame 1 (even while PlayerTeam==0 on SELECT FORCE) so faction UI branding & team unlock apply immediately!
    if ModHost and valid(st) then
        if not ModHost.active then
            local d=findBotFixDir()
            local f=d and io and io.open and io.open(d.."solo.ini","r") or nil
            if f then
                local o={ActiveMod="",EnabledMods="",ModPreset="",ModReskin=1,ModArmor=1}
                for line in f:lines() do
                    local em=line:match("^EnabledMods=([%w_%-%.,; ]*)")
                    if em~=nil then o.EnabledMods=em end
                    local am=line:match("^ActiveMod=([%w_%-%.]*)")
                    if am~=nil then o.ActiveMod=am end
                    local mp=line:match("^ModPreset=([%w_%-]*)")
                    if mp~=nil then o.ModPreset=mp end
                end
                f:close()
                if o.EnabledMods~="" or o.ActiveMod~="" then pcall(ModHost.syncFromIni,d,o) end
            end
        end
        if ModHost.active then
            if not ModHost.sectorsRenamed then pcall(ModHost.applySectorNames,st) end
            pcall(ModHost.applyUiBrandingAndTeamUnlock,st,pc,false)
        end
    end
    if (x.autoTest or x.pveServer) and valid(pc.PlayerState) and not pc.PlayerState.bIsABot and not pc.PlayerState.bOnlySpectator then
        local psAuto=pc.PlayerState
        local wantAutoTeam=(readLanIniFlags().humanTeam==1) and 1 or 2
        if psAuto.RepPlayerInfo.PlayerTeam==0 then
            psAuto.RepPlayerInfo.PlayerTeam=wantAutoTeam
            x.synced=wantAutoTeam
            log(("Auto/PvE auto-assigned local PlayerTeam -> %d for unattended battle"):format(wantAutoTeam))
        end
    end
    if not pc:IsDeploymentScreenVisible() then
        x.gear=nil;x.panelStart=nil;x.poll=24
        if x.listen and not x.traceFailed then
            if not safe(observeWarfare,x,g,pc) then x.traceFailed=true end
        end
        return
    end
    local ps,hud=pc.PlayerState,pc:GetHUD()
    if not valid(ps) or not valid(hud) then return end
    local screen=hud.m_deploymentScreen
    if not valid(screen) or not valid(screen.DEPLOYMENT) then return end
    local ui=screen.DEPLOYMENT
    -- Only dismiss a panel that stayed open across a real pawn restart.
    -- A freshly opened menu on a live player must remain available.
    local now=g:GetTimeSeconds(pc)
    local restart=ps.LastPawnRestartTime
    if x.panelStart==nil then x.panelStart=restart end
    local fresh=restart and restart>0 and restart~=x.panelStart and restart~=x.closedAt
    if ui.Player_Deploying or fresh then x.poll=2 end
    -- Track stuck deployment countdown: when HLLBotFix C++ is active, its native
    -- RestartPlayerAtTransform (+0x788) watchdog handles guaranteed soldier spawning;
    -- do NOT call gm:RestartPlayer(pc) (+0x778) here because HLL's GetDefaultPawnClassForController
    -- returns ShooterSpectatorPawn whenever PC is not in gm->SpawningPlayers (+0x3F8).
    if ui.Player_Deploying and ps.PlayingState~=2 then
        x.deployWaitAt=x.deployWaitAt or now
        if os.getenv("HLL_BOTFIX_ACTIVE")~="1" and now-x.deployWaitAt>=6.8 and now>=(x.deployRescueAt or 0) then
            x.deployRescueAt=now+3.5
            log(("Local deploy safety-net RestartPlayer after %.1fs"):format(now-x.deployWaitAt))
            pcall(function() gm:RestartPlayer(pc) end)
        end
    else
        x.deployWaitAt=nil;x.deployRescueAt=nil
    end
    -- Allow closing the deployment screen as soon as a fresh pawn is alive (even if Player_Deploying remained true)
    if fresh and ps.PlayingState==2 and not ps.bOnlySpectator
        and not ps.bIsInactive and not ps.bIsABot and hud:IsDeploymentMapOpen() then
        local age=now-restart
        if age>=0 and age<15 and (not ui.Player_Deploying or age>=0.35) then
            local pawn,ack=pc:K2_GetPawn(),pc.AcknowledgedPawn
            if valid(pawn) and valid(ack) and pawn:IsA("/Script/Engine.Character")
                and pawn:GetFullName()==ack:GetFullName() then
                if ui.Player_Deploying then pcall(function() ui.Player_Deploying=false end) end
                if x.gear and x.gear.restart==restart and x.gear.failed then x.poll=24;return end
                local ok,ready=pcall(gearCheck,x,pawn,ps,restart,age)
                if not ok then
                    report("Gear check stopped: "..tostring(ready))
                    x.gear={restart=restart,failed=true}
                    return
                end
                if not ready then return end
                -- Notify the owning local controller for an uncompleted deployment.
                -- Re-read HUD state on the next tick, never reuse pawn after notification.
                local q=x.gear
                if not q.notified and screen.bHasRespawned==false and not screen.HideDeploymentScreenRequested
                    and pc:IsA("/Script/HLL.ShooterPlayerController") then
                    q.notified=true
                    log("Gear local OnPlayerDeployed")
                    pc:OnPlayerDeployed()
                    return
                end
                x.gear=nil
                x.closedAt=restart
                x.lastRole=nil
                hud:HideDeploymentScreen()
                if not valid(pc) then return end
                local visible=pc:IsDeploymentScreenVisible()
                if not visible then
                    x.panelStart=nil;x.poll=24
                    if valid(hud) then hud:UpdateFocusAndMouse() end
                end
                log("Native deployment age_ms="..math.floor(age*1000+0.5)
                    .." panel="..tostring(visible).." restart="..tostring(restart))
                return
            end
        end
    end
    local team,map=ui.PlayerTeam,ui.DeploymentMap
    if not valid(map) or not valid(ui.SpawnPointContainer) then return end
    local info=ps.RepPlayerInfo
    local old,role=info.PlayerTeam,ps:GetPlayerRole()
    if x.autoTest and old==0 and not ps.bOnlySpectator and not ps.bIsInactive and not ps.bIsABot then
        info.PlayerTeam=2
        old=2
        x.synced=2
        log("AutoTest auto-assigned local PlayerTeam -> 2 (Allies) for unattended battle")
    end
    if x.synced and old~=x.synced then x.synced=nil end
    local switched=x.synced==old and team~=old and role==0 and ps.PlayingState~=2
    if (team==1 or team==2) and (old==0 or switched) and not ui.Player_Deploying
        and not ps.bOnlySpectator and not ps.bIsInactive and not ps.bIsABot then
        info.PlayerTeam=team
        x.synced=team
        log("Local PlayerTeam "..tostring(old).." -> "..tostring(ps.RepPlayerInfo.PlayerTeam))
    end
    if x.poll~=2 and info.PlayerTeam~=0 and role~=0 then x.poll=6 end
    local msg=table.concat({"players="..tostring(st.PlayerArray:GetArrayNum()),"team="..tostring(team),"actual="..tostring(info.PlayerTeam),
        "axis="..tostring(st.NumAxisPlayers),"allies="..tostring(st.NumAlliedPlayers),
        "role="..tostring(role),"kit="..tostring(ps:GetLoadoutID()),"state="..tostring(ps.PlayingState),
        "deploying="..tostring(ui.Player_Deploying),"canDeploy="..tostring(screen.bCanDeploy),
        "roleUI="..tostring(hud.RoleSelectionEnabledOnDeploymentScreen),
        "restart="..tostring(restart),"registered="..st.RegisteredSpawns:GetArrayNum(),
        "mapPoints="..map.SpawnPoints:GetArrayNum(),"nativeRows="..ui.SpawnPointContainer:GetChildrenCount()}," ")
    if msg~=x.status then log("Native "..msg);x.status=msg end
end


local nextAutoTravelPoll=0
local function pollAutoTestNext()
    if not autoTestArmed and not autoTestEnv and not (session and session.autoTest) then return end
    if not (io and io.open) then return end
    local nowClock=(os and os.clock) and os.clock() or 0
    if nowClock<nextAutoTravelPoll then return end
    nextAutoTravelPoll=nowClock+1.0
    if session and session.travelPending then return end
    local paths=botFixFileCandidates("autotest_next.txt")
    local raw,foundPath
    for _,pt in ipairs(paths) do
        local f=io.open(pt,"r")
        if f then raw=f:read("*l") or "";f:close();foundPath=pt;break end
    end
    if not foundPath then return end
    if os and os.remove then
        for _,pt in ipairs(paths) do pcall(os.remove,pt) end
    end
    raw=raw:gsub("^\239\187\191","")
    local target=raw:match("^%s*(/Game/[%w_/]+)%s*$")
    if not target then
        appendBotFixLog("AUTOTEST MAP TRAVEL ignored invalid target="..tostring(raw))
        return
    end
    local gi=(session and valid(session.gi)) and session.gi or nil
    if not gi then
        for _,cand in ipairs(FindAllOf("ShooterGameInstance") or {}) do
            if valid(cand) and cand:IsA("/Script/HLL.ShooterGameInstance") then gi=cand;break end
        end
    end
    if not valid(gi) then
        appendBotFixLog("AUTOTEST MAP TRAVEL aborted: ShooterGameInstance unavailable for "..target)
        return
    end
    local prev=session
    local mmPath=(prev and prev.path)
        or (pcall(function() return str(gi:GetMainMenuMap()) end) and str(gi:GetMainMenuMap()):match("^(/Game/[%w_/]+)"))
        or "/Game/Maps/MainMenu"
    local homeLeaf=(prev and prev.home) or mmPath:match("([^/]+)$"):lower()
    appendBotFixLog("=== AUTOTEST MAP TRAVEL -> "..target.." ===")
    if prev then safe(prepareSafeLeave,prev,"autotest map travel") else setLeavingFlag(true) end
    autoTestArmed=true
    if state then state.busy=true end
    local nextLeaf=target:match("([^/]+)$"):lower()
    local g=gs()
    local curSt=valid(g) and g:GetGameState(gi) or nil
    local oldWorld=valid(curSt) and curSt:GetFullName() or ""
    local nextSession={
        gi=gi,
        home=homeLeaf,
        path=mmPath,
        round=true,
        explorer=false,
        listen=true,
        autoTest=true,
        expected=nextLeaf,
        travelPending=true,
        travelFromWorld=oldWorld,
        travelStartedAt=(os and os.clock) and os.clock() or 0,
    }
    session=nextSession
    ExecuteInGameThreadWithDelay(450,function()
        if session~=nextSession or not valid(gi) then return end
        local g2=gs()
        local st2=valid(g2) and g2:GetGameState(gi) or nil
        if valid(st2) then
            -- Final sweep of any remaining bot PlayerStates before seamless travel begins
            pcall(function()
                local pa=st2.PlayerArray
                local n=pa:GetArrayNum()
                for i=n,1,-1 do
                    local q=pa[i]
                    if valid(q) and q.bIsABot==true then
                        local own=q:GetOwner()
                        if valid(own) and own:IsA("/Script/HLL.ShooterAIController") then
                            pcall(function() if valid(own:K2_GetPawn()) then own:UnPossess() end end)
                            pcall(function() own:SetLifeSpan(0.01) end)
                        end
                        pcall(function() q:K2_DestroyActor() end)
                    end
                end
            end)
            local rem=pcall(function() return st2.PlayerArray:GetArrayNum() end) and st2.PlayerArray:GetArrayNum() or -1
            appendBotFixLog(("AutoTest travel pre-check: target=%s remainingPlayers=%d"):format(target,rem))
            nextSession.travelFromWorld=st2:GetFullName()
        end
        nextSession.travelStartedAt=(os and os.clock) and os.clock() or 0
        nextSession.travelPending=false
        safe(indexAndPreloadCustomFactionAbilities,target)
        log("AutoTest Travel StartListenServer map="..target.." expected="..nextLeaf)
        launchLocalMapTarget(gi,target)
    end)
end

local function tickModPostMatchUi(x)
    if not ModHost or not ModHost.active or not x or x~=session or x.leaving or not x.round or not x.active or x.active~=x.expected then return end
    if not valid(x.gi) then return end
    local g=gs()
    local gm=g:GetGameMode(x.gi)
    local st=g:GetGameState(x.gi)
    if not valid(gm) or not valid(st) then return end
    local ms=str(gm:GetMatchState())
    local ended=(ms=="WaitingPostMatch" or ms=="LeavingMap" or ms=="GameOver")
    if not ended then
        pcall(function() ended=(st:HasMatchEnded()==true) end)
    end
    if not ended then return end
    local pc=g:GetPlayerController(x.gi,0)
    if not valid(pc) or not pc:IsLocalController() then return end
    pcall(ModHost.applyUiBrandingAndTeamUnlock,st,pc,true)
    -- Also keep vanilla end-of-round music muted during WaitingPostMatch
    if ModHost.manifest and ModHost.manifest.muteVanillaAudio then
        local nowClk=(os and os.clock) and os.clock() or 0
        if (nowClk-(x._lastPostMuteAt or 0))>=0.6 then
            x._lastPostMuteAt=nowClk
            pcall(function()
                for _,ac in ipairs(FindAllOf("AudioComponent") or {}) do
                    if valid(ac) then
                        local snd=""
                        pcall(function() snd=ac.Sound:GetFullName():lower() end)
                        if snd:find("music",1,true) or snd:find("erika",1,true) or snd:find("victory",1,true)
                           or snd:find("overthere",1,true) or snd:find("endofround",1,true) or snd:find("anthem",1,true)
                           or snd:find("march",1,true) or snd:find("defeat",1,true) then
                            pcall(function() ac:SetVolumeMultiplier(0.0); ac:Stop() end)
                        end
                    end
                end
            end)
        end
    end
end

local countdown=0
local function update()
    countdown=countdown-1
    local due=countdown<=0
    if due then countdown=10;safe(pollAutoTestTitleBypass);safe(pollAutoTestNext);if session then if session.client then safe(watchLanClient,session) else safe(track);safe(watchProgress) end end end
    if session and session.client then
        safe(LocalUnits.tickClient,session)
    elseif session and session.active and not session.client then
        safe(watchLeaveConfirmFast,session)
        safe(inspectLocal,session)
        safe(tickModPostMatchUi,session)
        safe(LocalUnits.tick,session)
        safe(LocalKit.tick,session)
    end
    safe(updateHullCompass,session)
    updateEnlist(due)
end
safe(setLeavingFlag,false)
LoopInGameThreadWithDelay(33,function() safe(update);return false end)
log(LocalUnits.build.." loaded; local rows="..#catalog)

