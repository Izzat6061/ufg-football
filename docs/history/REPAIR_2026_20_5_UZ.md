# UFG Football 2026 — 2026.20.5 / 28

2026-10-17. Asos: tekshirilgan 2026.20.4 / 27 manbalari. Talab: `Codex Dribbling Pressing Efootball Prompt (2).md` va foydalanuvchining kamerani taxminan 28 metrga ko‘tarish, silliqlashtirish haqidagi ko‘rsatmasi.

Talab faylining SHA-256 qiymati: `8bb3b911902f35923157b5eb8b8bb74865a16383f5008a4d372cf3f0ec6c0def`.

## Kamera: foydalanuvchining ko‘rsatmasi ustun olindi

Promptdagi 12–15 metrlik past kamera va futbolchini 1.14× kattalashtirish tavsiyasi qo‘llanmadi. Futbolchilar hozir yaxshi ko‘rinayotgani haqidagi ko‘rsatmaga muvofiq model o‘lchami saqlandi.

Standart kamera balandligi **28 m**, masofasi 36 m, FOV 25°. Sozlamalar mos ravishda 25–31 m, 33–41 m, 23.5–27.5°. Baland kamera stadion tomi bilan to‘qnashmasligi uchun tomning ichki cheti hisobga olindi. Chegara bo‘ylab o‘tish yumshoq; stadion geometriyasi yashirilmagan yoki o‘chirilmagan.

Oldingi ekranga sig‘dirish tuzatishi kamerani bevosita siljitardi. U olib tashlandi. Oddiy harakat, tez pas, to‘xtash va yo‘nalish almashishi tezlikka mos silliq kuzatiladi; FOV to‘p jarima maydoniga kirgani uchun birdan o‘zgarmaydi. TV sahnalari orasidagi ataylab qilingan keskin kadr almashishi oddiy o‘yin kamerasi kuzatuvidan alohida.

## Silliqlik va tasvir sifati

- `HumanoidBase::Put()` yangi vaqtli holat kelganidagina animatsiyani hisoblaydi va tarixga yozadi. Takroriy render kadrida saqlangan native holatlar aralashtiriladi; boshlang‘ich nol vaqt va vaqt orqaga qaytishi ham tekshirildi. Animatsiya kliplari, skelet va root motion almashtirilmagan.
- Android’da uch hakamning modeli to‘g‘ridan-to‘g‘ri yangilanadi. Ular uchun ikki bosqichli ish navbati va kutish yo‘li kamaytirildi; futbolchilarning GPU skinning yo‘li saqlandi.
- Boshqaruv holati tez tekshiriladi, lekin o‘zgarmagan tugmalar uchun `publishCanvas()` chaqirilmaydi. Quvvat shkalasi, kontekst, barmoq harakati va qayta ochilishdagi yangilanishlar saqlandi.
- Forma detallarining neytral yorug‘lik javobi kuchaytirildi. Futbolchi materialida oyoqdan ko‘krak/boshgacha chegaralangan 0.88…1.04 yorug‘lik koeffitsienti bor; o‘yinchi teksturasining mip tanlovi aniqlashtirildi. Bu jonli `playerskin=1` yo‘lida tekshirildi; sinovlarni chetlab o‘tuvchi 1.05/1.12 sharti qo‘shilmadi.
- Yuqori sifat 3200×1440, o‘rta 2400×1080, yengil 1600×720 gacha. Tasvir ikki marta kichraytirilmaydi. Oldingi ikki masshtabli gazon va qurilma imkoniyatiga mos 16× gacha filtr saqlandi. **3200×1440 — QHD+, haqiqiy 4K emas.**
- Yuqori sifatda EGL sirt uchun 4× MSAA so‘raladi. Mos kelmagan oyna yoki kontekstda oddiy sirtga xavfsiz qaytish bor; sRGB/linear variantlari ham tekshiriladi. Bu HDR ichki render targetlarining barchasida 4× MSAA kafolati degani emas. Qurilmadagi haqiqiy EGL imkoniyati telefon bilan tekshirilmagan.

## Gol uchun to‘rt bosqichli haqiqiy render sahnasi

`mobilegoalcelebration.hpp` va native render yo‘liga quyidagilar ulandi:

1. **600–2750 ms:** muallifning ko‘krakka ishorasi, yugurib kelishi, 0.56 m balandlikdagi sakrash, yarim aylanish va qo‘llarni yoyib qo‘nish holati. Kamera sakrash paytida barqaror qoladi, keyin portretga yaqinlashadi.
2. **2750–4250 ms:** uch yaqin sherik 0.76–0.88 m masofadagi guruhga keladi, yelka balandligida quchoqlashish va ruhlantirish harakatlari bajariladi. Kamera guruh atrofida yumshoq yoy bo‘ylab o‘tadi.
3. **4250–5200 ms:** ikki himoyachi yonma-yon yuradi; biri qo‘llari bilan norozilik bildiradi, ikkinchisi boshini tushiradi va chayqaydi.
4. **5200–6000 ms:** gol urgan jamoaning darvozaboni yoki boshqa sardor rolidagi futbolchi qo‘llarini ko‘taradi; keyin original takror yo‘liga o‘tiladi.

Sahna yetti ishtirokchi va mavjud 13 suyak bilan chegaralangan. Reklama to‘siqlari va darvoza to‘ridan xoli joyda render sahnasi tashkil qilinadi. Faqat ko‘rinish pozalari o‘zgaradi; o‘yinchi simulyatsiya koordinatasi, kontaktlar va to‘p kuchlari yozilmaydi. Qo‘shimcha xotira va hisob bor, «0% yuk / 0 bayt» deb da’vo qilinmaydi. Rig’da alohida barmoq suyaklari yo‘qligi sabab barmoqlar mustaqil animatsiyalanmaydi.

Render pozalari **original takror kadri yozilganidan keyin** qo‘llanadi. Dastlabki 800 ms native yozuv oynasi saqlandi. 600, 2750, 4250 va 5200 ms chegaralarida TV kadr almashadi; bir kadr ichidagi kamera tarixi uzilmaydi.

Tabloda gol muallifining ismi, klubi, klub rangi va shu uchrashuvdagi gollari ko‘rsatiladi. Avtogol alohida belgilanadi. Ishonchli futbolka raqami bo‘lmagan ma’lumotga uydirma raqam qo‘yilmadi. «O‘tkazib yuborish» 600 ms’dan so‘ng native holat orqali ishlaydi; u o‘yin yoki takror vaqtini qayta yozmaydi va takrorni bir marta ochadi. Oflayn vaqt nol bo‘lgani uchun tugmani yashiradigan maxsus shart qo‘shilmadi.

## Tekshiruv natijalari

- **O‘tdi:** kamera dvijokining haqiqiy proyeksiya matritsasi bilan 3672 statik va 13500 harakat holati; amaldagi 110×72 m maydon ham qamraldi. Tez/baland to‘p, qanot, turli ekranlar, tezlanish va yo‘nalish almashishi tekshirildi. Stadiondagi 900 ko‘rish chizig‘i tribuna/tom bilan to‘silmagan.
- **O‘tdi:** aniq `HumanoidBase::Put()` funksiyasida 1200 takroriy render kadrida animatsiya qayta hisoblanmadi va tarixga yozilmadi. To‘rtta render tezligida 100 yangi holat bir martadan hisoblandi; boshlang‘ich nol vaqt va vaqtning orqaga qaytishi tekshirildi.
- **O‘tdi:** gol rejissurasida 22680 vaqt/ishtirokchi/suyak namunasi va 6624 haqiqiy matritsali yuqori tana proyeksiyasi. Yetti ishtirokchi, sakrash, yarim aylanish, guruh masofasi, himoyachilar qadami, avtogol va bo‘sh muallif holatlari tekshirildi. EGL kontekst tanlashning 48 ssenariysi ham o‘tdi.
- **O‘tdi:** stadionning haqiqiy geometriyasida 126 gol kamerasi va 396 ishtirokchiga ko‘rish chizig‘i, ikki hujum yo‘nalishi va chekka burchaklar. Mavjud Ronaldo modeli (33047 uchburchak), tekstura va haqiqiy shader bilan oltita bo‘sh bo‘lmagan ko‘rik kadri olindi va ko‘rib chiqildi.
- **O‘tdi:** haqiqiy native skip va gol hisobi: 600 ms chegara, pauza/eskirgan/golsiz holatlar, 6000 ms tabiiy takror, bir martalik hodisa, vaqtlar saqlanishi; bitta futbolchining birinchi/ikkinchi goli, boshqa muallif, avtogol va bo‘sh ma’lumot. Original takror yozuvi va to‘rtta TV kadr almashishi ham tekshirildi.
- **O‘tdi:** barcha Java manbalari, to‘rtta ekran nisbatida gol muallifi/klubi/hisobi/avtogol va to‘liq ko‘rinadigan skip tugmasi. 1250 o‘zgarmagan boshqaruv tekshiruvi Canvas chaqiruvini bermadi; quvvat, kontekst va qayta ochilish yangilanishi saqlandi. Oldingi held Switch → Pass, stik/sprint va release regressiyalari ham o‘tdi.
- **O‘tdi:** to‘liq haqiqiy shader/gazon surati, 80 UV/filtr holati, 1/2/4/8/16× filtr chegaralari, uzoq detalning so‘nishi, oq chiziq va boshqa material izolyatsiyasi. Jonli `playerskin=1` bilan oyoq/tana/boshning 9 balandligi, neytral 0.88…1.04 javob va o‘zgarmagan shaffoflik tekshirildi. Model/skelet masshtabi saqlandi.
- **O‘tdi:** oldingi 2424 analog dribling holati, 256 kontakt/AI/qabul taqqoslashi, 24 marker yo‘nalishi; 1296 touch zarba mo‘ljali, 3888 jismoniy kontroller va 972 native zarba taqqoslashi; himoyachi tanlash, 650 ms kontakt tiklanishi, navbatdagi pas, yaqin razrez va charge chegaralari. Liga/kubok/CL saqlanishi, statistika, audio, tanaffus va original takror regressiyalari ham o‘tdi.
- **O‘tdi:** ARM64 va ARM32 joriy manbadan yig‘ildi; barcha mazkur tekshiruvlardan keyin APK yig‘ildi. Imzo, alignment, 2026.20.5 / 28, ilova ID, ikkala ABI va joriy native/shader/gazon/stadion/resurs hash’lari tekshirildi.

**APK SHA-256:** `6efc4826ca8c1fdf479cea8053ea9a15f81492c1688a5bed36d9859ec4f13d81`

V20.4 ning 1474 asosiy faylidan **1458 tasi aynan saqlandi**, 16 tasi ko‘rib chiqilgan doirada o‘zgardi; 3 ta chegaralangan asosiy fayl qo‘shildi. Upstream shader nusxasi ham sinxronlangan. Asl 460 yozuvli himoya ro‘yxati qayta yozilmadi: SHA-256 `b5bbd3caf83b0661411899f95b7bcbee6e9b9b00318e0ebbe05eb1b1c4e0d4c2`. Faqat uchta render/kesh/material fayli yangi alohida ruxsat ro‘yxatida; oldingi dribling va zarba ruxsatlari saqlangan.

Joriy farqlar va hash’lar: `V20_5_CHANGED_FILES.json`. Jurnallar, talab nusxasi va render ko‘riklari: `evidence/repair_2026_20_5/`. Eski `licenses/modified_files.json` oldingi reliz tarixidir. Avvalgi APK va manba ZIP fayllari saqlangan.

## Amaliy chegara va qayta yig‘ish

Telefon ulanmagan. Sinovlar haqiqiy C++ funksiyalarini dvijok matematikasi va boshqariladigan obyektlar bilan, shaderlarni esa kompyuterdagi WebGL/SwiftShader muhitida bajaradi. Modelning oltita ko‘rik kadri — haqiqiy model, tekstura, shader va rejissura nishonlari bilan olingan sinov renderi; u telefon o‘yini videosi emas, baza holati uchun idle klip ishlatilgan. Jonli o‘yin sahnasi native yurish/yugurish kliplarini tanlaydi.

Telefondagi boshqaruv hissi, uzun uchrashuv, qizish, batareya sarfi va **60 FPS tekshirilmagan yoki kafolatlanmagan**. APK debug imzoli.

```powershell
./project/tests/verify_cinema.ps1 -Zig C:/path/to/zig.exe
./project/verify_mobile.ps1 -Abi arm64-v8a
./project/verify_mobile.ps1 -Abi armeabi-v7a
./project/build_verified_apk.ps1
./project/tests/verify_apk.ps1
```

JDK 17, Android SDK 34, NDK 23.1.7779620, CMake 3.22.1, Node va Zig 0.13 ishlatilgan. Shader va render ko‘riklariga Microsoft Edge kerak. O‘sha talablardan tashqari muallifning eski ZIP fayllari sinovlarni ishlatish uchun talab qilinmaydi.
