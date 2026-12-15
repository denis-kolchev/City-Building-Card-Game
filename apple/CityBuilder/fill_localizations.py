"""Fill the app string catalog for the six supported UN languages."""
import json
import re
from pathlib import Path

path = Path(__file__).with_name("Localizable.xcstrings")
catalog = json.loads(path.read_text())

# These are the English source strings used by the SwiftUI screens and game log.
ui = {
"en": {},
"fr": {
"All four landmarks are built.":"Les quatre monuments sont construits.", "Anyone's turn":"À chaque tour", "Build all four landmarks before the other mayors do.":"Construisez les quatre monuments avant les autres maires.", "Build for %lld 🪙":"Construire pour %lld 🪙", "Build Nothing":"Ne rien construire", "Business Center":"Centre d’affaires", "Business Center: choose cards to swap.":"Centre d’affaires : choisissez les cartes à échanger.", "Cancel":"Annuler", "City Builder":"City Builder", "Click a card in the market or a landmark on your table to build it.":"Cliquez sur une carte du marché ou un monument de votre plateau pour le construire.", "Coins":"Pièces", "Don't Swap":"Ne pas échanger", "Easy Bot":"Bot facile", "Events":"Événements", "Hard Bot":"Bot difficile", "Human":"Humain", "Keep":"Garder", "Landmark":"Monument", "Landmarks":"Monuments", "Landmarks: %lld of %lld":"Monuments : %1$lld sur %2$lld", "Language":"Langue", "Market":"Marché", "Name of player %lld":"Nom du joueur %lld", "New Game":"Nouvelle partie", "No roll yet":"Aucun lancer", "Normal Bot":"Bot normal", "Not enough coins to build anything.":"Pas assez de pièces pour construire.", "Opponent":"Adversaire", "Others' turns":"Aux tours des autres", "Play Again":"Rejouer", "Player":"Joueur", "Player %lld":"Joueur %lld", "Players":"Joueurs", "Radio Tower":"Tour radio", "Radio Tower: keep the roll or roll again.":"Tour radio : gardez le résultat ou relancez.", "Roll 1 Die":"Lancer 1 dé", "Roll 1 or 2 dice.":"Lancez 1 ou 2 dés.", "Roll 2 Dice":"Lancer 2 dés", "Roll Again":"Relancer", "Start Game":"Commencer", "Swap":"Échanger", "The game is over.":"La partie est terminée.", "There are no copies of this card left.":"Il ne reste plus d’exemplaire de cette carte.", "There is no such card.":"Cette carte n’existe pas.", "These cards cannot be swapped.":"Ces cartes ne peuvent pas être échangées.", "This action is not available now.":"Cette action n’est pas disponible.", "This card is too expensive.":"Cette carte coûte trop cher.", "Turn":"Tour", "Two dice need the Railway Station.":"Il faut la gare pour lancer deux dés.", "Who plays for player %lld":"Qui joue pour le joueur %lld", "You can own only one copy of this card.":"Vous ne pouvez posséder qu’un exemplaire de cette carte.", "You give":"Vous donnez", "You need the Railway Station to roll 2 dice.":"Il faut la gare pour lancer deux dés.", "You take":"Vous recevez", "Your turn":"À votre tour",
"%@ builds nothing":"%@ ne construit rien", "%@ keeps the roll":"%@ garde le résultat", "%@ rolls again":"%@ relance", "%@ wins!":"%@ gagne !", "%@'s turn":"Au tour de %@", "%lld left":"%lld restantes", "%@ is thinking…":"%@ réfléchit…", "%@ is making a move…":"%@ joue…", "%@ rolls %lld":"%@ lance le dé : %2$lld", "%@ rolls %lld + %lld = %lld":"%@ lance les dés : %2$lld + %3$lld = %4$lld", "%@ may reroll (Radio Tower)":"%@ peut relancer (Tour radio)", "%@ takes another turn (Amusement Park)":"%@ rejoue (Parc d’attractions)", "%@ rolled %lld. Keep the roll or roll again?":"%@ a obtenu %2$lld. Garder ou relancer ?", "%@ · Landmarks: %lld of %lld":"%@ · Monuments : %2$lld sur %3$lld", "%@ gets %lld 🪙 from %@":"%@ reçoit %2$lld 🪙 de %@", "%@ pays %@ %lld 🪙 for %@":"%@ paie %2$@ %3$lld 🪙 pour %@", "%@ builds %@ for %lld 🪙":"%@ construit %@ pour %3$lld 🪙", "%@ gives %@ to %@ for %@":"%@ échange %@ avec %@ contre %@", "Roll 1 Die":"Lancer 1 dé", "Others' turns":"Aux tours des autres", "Language":"Langue",
"%@ may swap establishments (Business Center)":"%@ peut échanger des établissements (Centre d’affaires)", "Swap one of your establishments for an opponent's one. Purple cards and landmarks cannot be swapped.":"Échangez un établissement contre celui d’un adversaire. Les cartes violettes et les monuments ne peuvent pas être échangés.",
},
"es": {
"All four landmarks are built.":"Se han construido los cuatro monumentos.", "Anyone's turn":"En cualquier turno", "Build all four landmarks before the other mayors do.":"Construye los cuatro monumentos antes que los demás alcaldes.", "Build for %lld 🪙":"Construir por %lld 🪙", "Build Nothing":"No construir", "Business Center":"Centro de negocios", "Business Center: choose cards to swap.":"Centro de negocios: elige las cartas para intercambiar.", "Cancel":"Cancelar", "City Builder":"City Builder", "Click a card in the market or a landmark on your table to build it.":"Haz clic en una carta del mercado o un monumento de tu tablero para construirlo.", "Coins":"Monedas", "Don't Swap":"No intercambiar", "Easy Bot":"Bot fácil", "Events":"Eventos", "Hard Bot":"Bot difícil", "Human":"Persona", "Keep":"Conservar", "Landmark":"Monumento", "Landmarks":"Monumentos", "Landmarks: %lld of %lld":"Monumentos: %1$lld de %2$lld", "Language":"Idioma", "Market":"Mercado", "Name of player %lld":"Nombre del jugador %lld", "New Game":"Nueva partida", "No roll yet":"Aún no se ha tirado", "Normal Bot":"Bot normal", "Not enough coins to build anything.":"No tienes monedas suficientes para construir.", "Opponent":"Rival", "Others' turns":"En los turnos de los demás", "Play Again":"Volver a jugar", "Player":"Jugador", "Player %lld":"Jugador %lld", "Players":"Jugadores", "Radio Tower":"Torre de radio", "Radio Tower: keep the roll or roll again.":"Torre de radio: conserva la tirada o vuelve a tirar.", "Roll 1 Die":"Tirar 1 dado", "Roll 1 or 2 dice.":"Tira 1 o 2 dados.", "Roll 2 Dice":"Tirar 2 dados", "Roll Again":"Volver a tirar", "Start Game":"Empezar", "Swap":"Intercambiar", "The game is over.":"La partida ha terminado.", "There are no copies of this card left.":"No quedan copias de esta carta.", "There is no such card.":"Esa carta no existe.", "These cards cannot be swapped.":"No se pueden intercambiar estas cartas.", "This action is not available now.":"Esta acción no está disponible ahora.", "This card is too expensive.":"Esta carta es demasiado cara.", "Turn":"Turno", "Two dice need the Railway Station.":"Necesitas la estación de tren para tirar dos dados.", "Who plays for player %lld":"Quién juega por el jugador %lld", "You can own only one copy of this card.":"Solo puedes tener una copia de esta carta.", "You give":"Entregas", "You need the Railway Station to roll 2 dice.":"Necesitas la estación de tren para tirar dos dados.", "You take":"Recibes", "Your turn":"En tu turno",
"%@ builds nothing":"%@ no construye", "%@ keeps the roll":"%@ conserva la tirada", "%@ rolls again":"%@ vuelve a tirar", "%@ wins!":"¡%@ gana!", "%@'s turn":"Turno de %@", "%lld left":"quedan %lld", "%@ is thinking…":"%@ está pensando…", "%@ is making a move…":"%@ está jugando…", "%@ rolls %lld":"%@ tira el dado: %2$lld", "%@ rolls %lld + %lld = %lld":"%@ tira los dados: %2$lld + %3$lld = %4$lld", "%@ may reroll (Radio Tower)":"%@ puede volver a tirar (Torre de radio)", "%@ takes another turn (Amusement Park)":"%@ juega otra vez (Parque de atracciones)", "%@ rolled %lld. Keep the roll or roll again?":"%@ sacó %2$lld. ¿Conservar la tirada o volver a tirar?", "%@ · Landmarks: %lld of %lld":"%@ · Monumentos: %2$lld de %3$lld", "%@ gets %lld 🪙 from %@":"%@ recibe %2$lld 🪙 de %@", "%@ pays %@ %lld 🪙 for %@":"%@ paga %2$@ %3$lld 🪙 por %@", "%@ builds %@ for %lld 🪙":"%@ construye %@ por %3$lld 🪙", "%@ gives %@ to %@ for %@":"%@ entrega %@ a %@ a cambio de %@",
"%@ may swap establishments (Business Center)":"%@ puede intercambiar establecimientos (Centro de negocios)", "Swap one of your establishments for an opponent's one. Purple cards and landmarks cannot be swapped.":"Intercambia uno de tus establecimientos por el de un rival. No se pueden intercambiar las cartas moradas ni los monumentos.",
},
"zh": {
"All four landmarks are built.":"四座地标都已建成。", "Anyone's turn":"任何人的回合", "Build all four landmarks before the other mayors do.":"在其他市长之前建成全部四座地标。", "Build for %lld 🪙":"花费 %lld 🪙 建造", "Build Nothing":"不建造", "Business Center":"商业中心", "Business Center: choose cards to swap.":"商业中心：选择要交换的卡牌。", "Cancel":"取消", "City Builder":"城市建造者", "Click a card in the market or a landmark on your table to build it.":"点击市场中的卡牌或自己桌上的地标来建造。", "Coins":"金币", "Don't Swap":"不交换", "Easy Bot":"简单电脑玩家", "Events":"事件", "Hard Bot":"困难电脑玩家", "Human":"玩家", "Keep":"保留", "Landmark":"地标", "Landmarks":"地标", "Landmarks: %lld of %lld":"地标：%1$lld / %2$lld", "Language":"语言", "Market":"市场", "Name of player %lld":"玩家 %lld 的名称", "New Game":"新游戏", "No roll yet":"尚未掷骰", "Normal Bot":"普通电脑玩家", "Not enough coins to build anything.":"金币不足，无法建造。", "Opponent":"对手", "Others' turns":"其他人的回合", "Play Again":"再玩一次", "Player":"玩家", "Player %lld":"玩家 %lld", "Players":"玩家人数", "Radio Tower":"无线电塔", "Radio Tower: keep the roll or roll again.":"无线电塔：保留结果或重新掷骰。", "Roll 1 Die":"掷一个骰子", "Roll 1 or 2 dice.":"掷一个或两个骰子。", "Roll 2 Dice":"掷两个骰子", "Roll Again":"重新掷骰", "Start Game":"开始游戏", "Swap":"交换", "The game is over.":"游戏结束。", "There are no copies of this card left.":"这张卡牌已售罄。", "There is no such card.":"没有这张卡牌。", "These cards cannot be swapped.":"这些卡牌不能交换。", "This action is not available now.":"当前无法执行此操作。", "This card is too expensive.":"这张卡牌太贵了。", "Turn":"回合", "Two dice need the Railway Station.":"需要火车站才能掷两个骰子。", "Who plays for player %lld":"玩家 %lld 由谁控制", "You can own only one copy of this card.":"每张卡牌最多拥有一张。", "You give":"你交出", "You need the Railway Station to roll 2 dice.":"需要火车站才能掷两个骰子。", "You take":"你获得", "Your turn":"你的回合",
"%@ builds nothing":"%@ 什么也没建造", "%@ keeps the roll":"%@ 保留结果", "%@ rolls again":"%@ 重新掷骰", "%@ wins!":"%@ 获胜！", "%@'s turn":"轮到 %@", "%lld left":"剩余 %lld 张", "%@ is thinking…":"%@ 正在思考…", "%@ is making a move…":"%@ 正在行动…", "%@ rolls %lld":"%@ 掷出 %2$lld", "%@ rolls %lld + %lld = %lld":"%@ 掷出 %2$lld + %3$lld = %4$lld", "%@ may reroll (Radio Tower)":"%@ 可以重新掷骰（无线电塔）", "%@ takes another turn (Amusement Park)":"%@ 再行动一次（游乐园）", "%@ rolled %lld. Keep the roll or roll again?":"%@ 掷出了 %2$lld。保留还是重掷？", "%@ · Landmarks: %lld of %lld":"%@ · 地标：%2$lld / %3$lld", "%@ gets %lld 🪙 from %@":"%1$@ 从 %3$@ 获得 %2$lld 🪙", "%@ pays %@ %lld 🪙 for %@":"%1$@ 为 %4$@ 向 %2$@ 支付 %3$lld 🪙", "%@ builds %@ for %lld 🪙":"%1$@ 花费 %3$lld 🪙 建造了 %2$@", "%@ gives %@ to %@ for %@":"%@ 将 %@ 交给 %@，换取 %@",
"%@ may swap establishments (Business Center)":"%@ 可以交换商铺（商业中心）", "Swap one of your establishments for an opponent's one. Purple cards and landmarks cannot be swapped.":"用你的一张商铺卡与对手交换。紫色卡牌和地标不能交换。",
},
"ar": {
"All four landmarks are built.":"تم بناء المعالم الأربعة.", "Anyone's turn":"في دور أي لاعب", "Build all four landmarks before the other mayors do.":"ابنِ المعالم الأربعة قبل رؤساء البلديات الآخرين.", "Build for %lld 🪙":"ابنِ مقابل %lld 🪙", "Build Nothing":"لا تبنِ شيئًا", "Business Center":"مركز الأعمال", "Business Center: choose cards to swap.":"مركز الأعمال: اختر البطاقات للتبادل.", "Cancel":"إلغاء", "City Builder":"بناء المدينة", "Click a card in the market or a landmark on your table to build it.":"انقر على بطاقة في السوق أو معلم على طاولتك لبنائه.", "Coins":"عملات", "Don't Swap":"لا تبدّل", "Easy Bot":"روبوت سهل", "Events":"الأحداث", "Hard Bot":"روبوت صعب", "Human":"إنسان", "Keep":"احتفظ", "Landmark":"مَعْلَم", "Landmarks":"المعالم", "Landmarks: %lld of %lld":"المعالم: %1$lld من %2$lld", "Language":"اللغة", "Market":"السوق", "Name of player %lld":"اسم اللاعب %lld", "New Game":"لعبة جديدة", "No roll yet":"لم تُرمَ النردات بعد", "Normal Bot":"روبوت عادي", "Not enough coins to build anything.":"لا توجد عملات كافية للبناء.", "Opponent":"الخصم", "Others' turns":"في أدوار الآخرين", "Play Again":"العب مجددًا", "Player":"اللاعب", "Player %lld":"اللاعب %lld", "Players":"اللاعبون", "Radio Tower":"برج الراديو", "Radio Tower: keep the roll or roll again.":"برج الراديو: احتفظ بالنتيجة أو أعد الرمي.", "Roll 1 Die":"ارمِ نردًا واحدًا", "Roll 1 or 2 dice.":"ارمِ نردًا واحدًا أو اثنين.", "Roll 2 Dice":"ارمِ نردين", "Roll Again":"أعد الرمي", "Start Game":"ابدأ اللعبة", "Swap":"تبادل", "The game is over.":"انتهت اللعبة.", "There are no copies of this card left.":"لم تعد هناك نسخ من هذه البطاقة.", "There is no such card.":"لا توجد هذه البطاقة.", "These cards cannot be swapped.":"لا يمكن تبادل هذه البطاقات.", "This action is not available now.":"هذا الإجراء غير متاح الآن.", "This card is too expensive.":"هذه البطاقة باهظة جدًا.", "Turn":"الدور", "Two dice need the Railway Station.":"تحتاج إلى محطة القطار لرمي نردين.", "Who plays for player %lld":"من يلعب للاعب %lld", "You can own only one copy of this card.":"يمكنك امتلاك نسخة واحدة فقط من هذه البطاقة.", "You give":"أنت تعطي", "You need the Railway Station to roll 2 dice.":"تحتاج إلى محطة القطار لرمي نردين.", "You take":"أنت تأخذ", "Your turn":"في دورك",
"%@ builds nothing":"%@ لم يبنِ شيئًا", "%@ keeps the roll":"%@ يحتفظ بالنتيجة", "%@ rolls again":"%@ يعيد رمي النرد", "%@ wins!":"%@ يفوز!", "%@'s turn":"دور %@", "%lld left":"المتبقي %lld", "%@ is thinking…":"%@ يفكر…", "%@ is making a move…":"%@ ينفّذ حركة…", "%@ rolls %lld":"%@ رمى %2$lld", "%@ rolls %lld + %lld = %lld":"%@ رمى %2$lld + %3$lld = %4$lld", "%@ may reroll (Radio Tower)":"يمكن لـ %@ إعادة الرمي (برج الراديو)", "%@ takes another turn (Amusement Park)":"يلعب %@ دورًا آخر (مدينة الملاهي)", "%@ rolled %lld. Keep the roll or roll again?":"ظهرت لـ %@ نتيجة %2$lld. احتفظ بها أم أعد الرمي؟", "%@ · Landmarks: %lld of %lld":"%@ · المعالم: %2$lld من %3$lld", "%@ gets %lld 🪙 from %@":"حصل %@ على %2$lld 🪙 من %@", "%@ pays %@ %lld 🪙 for %@":"يدفع %1$@ مبلغ %3$lld 🪙 إلى %2$@ مقابل %4$@", "%@ builds %@ for %lld 🪙":"يبني %@ بطاقة %@ مقابل %3$lld 🪙", "%@ gives %@ to %@ for %@":"يعطي %@ بطاقة %@ إلى %@ مقابل %@",
"%@ may swap establishments (Business Center)":"يمكن لـ %@ تبادل المنشآت (مركز الأعمال)", "Swap one of your establishments for an opponent's one. Purple cards and landmarks cannot be swapped.":"بدّل إحدى منشآتك بمنشأة لدى خصمك. لا يمكن تبديل البطاقات البنفسجية والمعالم.",
}
}

# Card text is keyed by card identity, so each platform can share the same catalog.
cards = {
"fr": {
"AmusementPark":("Parc d’attractions","Obtenez un nouveau tour si vous faites un double."),"AnimalFarm":("Ferme","Recevez 1 pièce de la banque."),"AppleOrchard":("Verger de pommiers","Recevez 3 pièces de la banque."),"Bakery":("Boulangerie","Recevez 1 pièce de la banque."),"BusinessCenter":("Centre d’affaires","Échangez l’un de vos établissements contre celui d’un adversaire. Les cartes violettes et les monuments ne peuvent pas être échangés."),"Cafe":("Café","Prenez 1 pièce au joueur qui a lancé les dés."),"CheeseFactory":("Fromagerie","Recevez 3 pièces pour chacune de vos fermes."),"Forest":("Forêt","Recevez 1 pièce de la banque."),"FruitMarket":("Marché aux fruits","Recevez 2 pièces pour chacun de vos champs de blé et vergers."),"FurnitureFactory":("Usine de meubles","Recevez 3 pièces pour chacune de vos forêts et mines."),"Mine":("Mine","Recevez 5 pièces de la banque."),"RadioTower":("Tour radio","Une fois par tour, vous pouvez relancer les dés."),"RailwayStation":("Gare","Vous pouvez lancer 1 ou 2 dés."),"Restaurant":("Restaurant","Prenez 2 pièces au joueur qui a lancé les dés."),"Shop":("Magasin","Recevez 3 pièces de la banque."),"ShoppingMall":("Centre commercial","Vos cafés, restaurants, boulangeries et magasins rapportent 1 pièce supplémentaire."),"Stadium":("Stade","Prenez 2 pièces à chaque autre joueur."),"TVCenter":("Centre de télévision","Prenez 5 pièces à l’adversaire le plus riche."),"WheatField":("Champ de blé","Recevez 1 pièce de la banque.")},
"es": {
"AmusementPark":("Parque de atracciones","Si sacas dobles, juega otro turno."),"AnimalFarm":("Granja","Recibe 1 moneda del banco."),"AppleOrchard":("Huerto de manzanos","Recibe 3 monedas del banco."),"Bakery":("Panadería","Recibe 1 moneda del banco."),"BusinessCenter":("Centro de negocios","Intercambia uno de tus establecimientos por el de un rival. No se pueden intercambiar las cartas moradas ni los monumentos."),"Cafe":("Café","Toma 1 moneda del jugador que tiró los dados."),"CheeseFactory":("Fábrica de queso","Recibe 3 monedas por cada una de tus granjas."),"Forest":("Bosque","Recibe 1 moneda del banco."),"FruitMarket":("Mercado de frutas","Recibe 2 monedas por cada campo de trigo y huerto de manzanos."),"FurnitureFactory":("Fábrica de muebles","Recibe 3 monedas por cada bosque y mina."),"Mine":("Mina","Recibe 5 monedas del banco."),"RadioTower":("Torre de radio","Una vez por turno puedes volver a tirar los dados."),"RailwayStation":("Estación de tren","Puedes tirar 1 o 2 dados."),"Restaurant":("Restaurante","Toma 2 monedas del jugador que tiró los dados."),"Shop":("Tienda","Recibe 3 monedas del banco."),"ShoppingMall":("Centro comercial","Tus cafés, restaurantes, panaderías y tiendas ganan 1 moneda más."),"Stadium":("Estadio","Toma 2 monedas de cada otro jugador."),"TVCenter":("Centro de televisión","Toma 5 monedas del rival más rico."),"WheatField":("Campo de trigo","Recibe 1 moneda del banco.")},
"zh": {
"AmusementPark":("游乐园","掷出对子即可再行动一次。"),"AnimalFarm":("牧场","从银行获得 1 枚金币。"),"AppleOrchard":("苹果园","从银行获得 3 枚金币。"),"Bakery":("面包店","从银行获得 1 枚金币。"),"BusinessCenter":("商业中心","用一张自己的商铺卡与对手交换；紫色卡牌和地标不能交换。"),"Cafe":("咖啡馆","从掷骰子的玩家处拿取 1 枚金币。"),"CheeseFactory":("奶酪工厂","每拥有一座牧场，从银行获得 3 枚金币。"),"Forest":("森林","从银行获得 1 枚金币。"),"FruitMarket":("水果市场","每拥有一座麦田或苹果园，获得 2 枚金币。"),"FurnitureFactory":("家具工厂","每拥有一座森林或矿山，获得 3 枚金币。"),"Mine":("矿山","从银行获得 5 枚金币。"),"RadioTower":("无线电塔","每回合可以重新掷骰一次。"),"RailwayStation":("火车站","可以掷一个或两个骰子。"),"Restaurant":("餐厅","从掷骰子的玩家处拿取 2 枚金币。"),"Shop":("商店","从银行获得 3 枚金币。"),"ShoppingMall":("购物中心","你的咖啡馆、餐厅、面包店和商店额外获得 1 枚金币。"),"Stadium":("体育场","从其他每位玩家处拿取 2 枚金币。"),"TVCenter":("电视中心","从金币最多的对手处拿取 5 枚金币。"),"WheatField":("麦田","从银行获得 1 枚金币。")},
"ar": {
"AmusementPark":("مدينة الملاهي","إذا رميت رقمين متطابقين، العب دورًا آخر."),"AnimalFarm":("مزرعة الحيوانات","احصل على عملة واحدة من البنك."),"AppleOrchard":("بستان التفاح","احصل على 3 عملات من البنك."),"Bakery":("المخبز","احصل على عملة واحدة من البنك."),"BusinessCenter":("مركز الأعمال","بدّل منشأة واحدة لك بمنشأة لدى خصمك. لا يمكن تبديل البطاقات البنفسجية والمعالم."),"Cafe":("المقهى","خذ عملة واحدة من اللاعب الذي رمى النرد."),"CheeseFactory":("مصنع الجبن","احصل على 3 عملات عن كل مزرعة حيوانات تملكها."),"Forest":("الغابة","احصل على عملة واحدة من البنك."),"FruitMarket":("سوق الفاكهة","احصل على عملتين عن كل حقل قمح وبستان تفاح تملكه."),"FurnitureFactory":("مصنع الأثاث","احصل على 3 عملات عن كل غابة ومنجم تملكهما."),"Mine":("المنجم","احصل على 5 عملات من البنك."),"RadioTower":("برج الراديو","يمكنك إعادة رمي النرد مرة واحدة في كل دور."),"RailwayStation":("محطة القطار","يمكنك رمي نرد واحد أو نردين."),"Restaurant":("المطعم","خذ عملتين من اللاعب الذي رمى النرد."),"Shop":("المتجر","احصل على 3 عملات من البنك."),"ShoppingMall":("مركز التسوق","تمنحك المقاهي والمطاعم والمخابز والمتاجر عملة إضافية."),"Stadium":("الملعب","خذ عملتين من كل لاعب آخر."),"TVCenter":("مركز التلفزيون","خذ 5 عملات من أغنى خصم."),"WheatField":("حقل القمح","احصل على عملة واحدة من البنك.")},
}

for locale in ("fr", "es", "zh", "ar"):
    translations = ui[locale]
    for key, value in translations.items():
        item = catalog["strings"].get(key)
        if item is None:
            continue
        item.setdefault("localizations", {})[locale] = {"stringUnit": {"state":"translated", "value":value}}
    for key, (name, description) in cards[locale].items():
        for suffix, value in (("name", name), ("description", description)):
            item = catalog["strings"][f"card.{key}.{suffix}"]
            item.setdefault("localizations", {})[locale] = {"stringUnit": {"state":"translated", "value":value}}

catalog["strings"]["Language"].setdefault("localizations", {})["ru"] = {
    "stringUnit": {"state": "translated", "value": "Язык"}
}

# Keep the card wording aligned with the actual game rules.
for key, description in {
    "BusinessCenter": "Swap one of your establishments for an opponent's. Purple cards and landmarks cannot be swapped.",
    "TVCenter": "Take 5 coins from the richest opponent.",
}.items():
    catalog["strings"][f"card.{key}.description"].setdefault("localizations", {})["en"] = {
        "stringUnit": {"state": "translated", "value": description}
    }

restart_key = "Restart the app to apply the selected language."
restart_translations = {
    "fr": "Redémarrez l’application pour appliquer la langue choisie.",
    "es": "Reinicia la aplicación para aplicar el idioma seleccionado.",
    "zh": "重新启动应用以应用所选语言。",
    "ar": "أعد تشغيل التطبيق لتطبيق اللغة المحددة.",
    "ru": "Перезапустите приложение, чтобы применить выбранный язык.",
}
catalog["strings"][restart_key] = {
    "localizations": {
        locale: {"stringUnit": {"state": "translated", "value": value}}
        for locale, value in restart_translations.items()
    }
}

qt_only = {
    "Dice": {"fr":"Dés", "es":"Dados", "zh":"骰子", "ar":"النرد", "ru":"Кубики"},
    "1 coin": {"fr":"1 pièce", "es":"1 moneda", "zh":"1 枚金币", "ar":"عملة واحدة", "ru":"1 монета"},
    "%1 coins": {"fr":"%1 pièces", "es":"%1 monedas", "zh":"%1 枚金币", "ar":"%1 عملات", "ru":"%1 монет"},
    "Shortcut: 1": {"fr":"Raccourci : 1", "es":"Atajo: 1", "zh":"快捷键：1", "ar":"اختصار: 1", "ru":"Клавиша: 1"},
    "Shortcut: 2": {"fr":"Raccourci : 2", "es":"Atajo: 2", "zh":"快捷键：2", "ar":"اختصار: 2", "ru":"Клавиша: 2"},
    "Shortcut: %1": {"fr":"Raccourci : %1", "es":"Atajo: %1", "zh":"快捷键：%1", "ar":"اختصار: %1", "ru":"Клавиша: %1"},
    "Game": {"fr":"Partie", "es":"Juego", "zh":"游戏", "ar":"اللعبة", "ru":"Игра"},
    "Quit": {"fr":"Quitter", "es":"Salir", "zh":"退出", "ar":"إنهاء", "ru":"Выход"},
    "Card Shop": {"fr":"Boutique de cartes", "es":"Tienda de cartas", "zh":"卡牌商店", "ar":"متجر البطاقات", "ru":"Магазин карт"},
}
for source, values in qt_only.items():
    catalog["strings"][source] = {
        "localizations": {
            locale: {"stringUnit": {"state":"translated", "value": value}}
            for locale, value in values.items()
        }
    }

for language_name in ("English", "العربية", "中文", "Français", "Русский", "Español"):
    catalog["strings"].setdefault(language_name, {})["shouldTranslate"] = False

path.write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + "\n")

# The Qt app uses QTranslator. Export the same catalog using Qt's positional
# placeholder syntax, and map the card text from CardsDataConfig.ini as well.
root = path.parents[2]
ini = (root / "CardsDataConfig.ini").read_text()
sections = {}
for section in re.split(r"\n(?=\[Card_)", ini):
    match = re.search(r"\[Card_(\d+)\]", section)
    if match:
        sections[int(match.group(1))] = dict(re.findall(r"^(title|description)=(.*)$", section, re.M))
card_keys = ["RailwayStation", "ShoppingMall", "AmusementPark", "RadioTower", "WheatField",
             "AnimalFarm", "Bakery", "Cafe", "Shop", "Forest", "Stadium", "TVCenter",
             "BusinessCenter", "CheeseFactory", "FurnitureFactory", "Mine", "Restaurant",
             "AppleOrchard", "FruitMarket"]

def qt_placeholders(value):
    token = re.compile(r"%(\d+)\$[@a-zA-Z]+|%@|%lld")
    highest = [0]
    def convert(match):
        if match.group(1):
            index = int(match.group(1))
            highest[0] = max(highest[0], index)
        else:
            highest[0] += 1
            index = highest[0]
        return f"%{index}"
    return token.sub(convert, value)

translation_dir = root / "translations"
translation_dir.mkdir(exist_ok=True)
for locale in ("en", "ar", "zh", "fr", "ru", "es"):
    pairs = {}
    for key, item in catalog["strings"].items():
        if key.startswith("card.") or item.get("shouldTranslate") is False:
            continue
        value = item.get("localizations", {}).get(locale, {}).get("stringUnit", {}).get("value")
        if key and value:
            pairs[qt_placeholders(key)] = qt_placeholders(value)
    for index, fields in sections.items():
        if index >= len(card_keys):
            continue
        key = card_keys[index]
        for field, suffix in (("title", "name"), ("description", "description")):
            entry = catalog["strings"].get(f"card.{key}.{suffix}", {})
            value = entry.get("localizations", {}).get(locale, {}).get("stringUnit", {}).get("value")
            if value and fields.get(field):
                pairs[fields[field]] = value
    if "Language" in pairs:
        pairs["&Language"] = "&" + pairs["Language"]
    for source in ("Game", "New Game", "Quit"):
        if source in pairs:
            pairs["&" + source] = "&" + pairs[source]
    (translation_dir / f"citybuilder_{locale}.json").write_text(
        json.dumps(pairs, ensure_ascii=False, indent=2) + "\n"
    )
