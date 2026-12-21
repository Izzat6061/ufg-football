# UFG Football 2026 — 2026.20.3 dribling va pressing tuzatishlari

Versiya: **2026.20.3 / 26**. Sana: 2026-10-17. Baza: tekshirilgan 2026.20.2.

Foydalanuvchi bergan `Codex Dribbling Pressing Efootball Prompt.md` takliflari joriy kod bilan tekshirildi. Undagi kamera va kesh ishlari avvalgi bosqichda mavjud edi. Yangi o‘zgarishlar mobil dribling, haqiqiy pressing va faol futbolchi halqasiga qaratildi.

## Dribling

- Asosiy sabab tasdiqlandi: to‘pga yurish yordamchisi mobil futbolchida ham eski tana yo‘nalishini ishlatgan. Endi to‘p oyoq yaqinida bo‘lsa, joriy stik yo‘nalishi, uning analog tezligi va qo‘yib yuborilishi hisobga olinadi. Yo‘nalish yordami to‘pga yaqinlikka qarab aralashadi; keskin yo‘nalish o‘zgarishi butunlay e’tiborsiz qolmaydi.
- Yaqin boshqaruv faqat faol touch futbolchisi to‘pga ega bo‘lgan, to‘p 1.35 m ichida va pastda bo‘lgan jonli o‘yinda yoqiladi. Pauza, standart vaziyat, darvozabonda ushlangan to‘p, buferlangan pas/zarba, baland yoki uzoq to‘p va oddiy AI bu yo‘lga kirmaydi. Pas qabul qilishning native trap yo‘li saqlandi.
- Native `GetBallControlVector` ichida jonli yo‘nalish ulushi oshirildi, eski animatsiya/inersiya ulushi va raqib yaqinlashgandagi uzoqqa tepish kamaytirildi. Rejalangan keyingi tegish vaqti qisqartirildi. To‘p koordinatasi majburan ko‘chirilmaydi; mavjud to‘p fizikasi va kontakt animatsiyasi ishlaydi.
- Oddiy harakatni qayta tanlash avvalgi xavfsiz retarget yo‘lini ishlatadi. Yaqin boshqaruvda qo‘shimcha o‘zgarish chegaralari yumshatildi, harakatdan BallControl’ga qaytish cheklovi 600 ms dan 160 ms ga qisqartirildi. Birinchi uch kadr va hali bajarilmagan kontakt bu yumshatishga kirmaydi. Animatsiya kliplari, skelet va Root Motion fayllari o‘zgartirilmadi.

## Pressing va to‘p olish

- `haste` faqat pressing tugmasi emasligi aniqlandi. Qo‘shimcha tezlik faqat haqiqiy mobil pressing yoki muddati tugamagan jamoaviy pressing yordamchisiga qo‘llanadi. Oddiy AI quvishi, Match-Up, pauza, o‘z jamoasi egaligi va havodagi to‘p uchun bu o‘zgarish ishlamaydi. Tezlik futbolchining maksimumidan oshmaydi; 0.30 m ichida majburiy tezlik qo‘shilmaydi.
- Faol pressingdagi Interfere buyrug‘i yaqin kelajakdagi to‘pga yo‘naladi. 1.45 m ichidagi past to‘p uchun BallControl duel chegarasi 0.25 dan 0.06 ga tushirildi; designated-player, to‘p tezligi/balandligi va darvozabon ushlab turishi haqidagi native himoyalar qoladi.
- Haqiqiy Interfere kontaktida past va yaqin to‘p yumshoqroq, boshqaruv yo‘nalishiga mos tegish oladi. To‘pni 0.5–1.5 m/s yuqoriga otish o‘rniga boshlang‘ich vertikal tezlik 0.04–0.22 m/s. Bu metr balandlik degani emas. Native bumpy-ride aralashmasi saqlanadi: har bir to‘p olish kafolatli egalik bo‘lmaydi.
- Nazoratli kontakt intentional-nonkicked sifatida va bitta kontakt yozuvi bilan qayd etiladi. Hujjatdagi `UpdatePossessionStats(false)` amalda darhol qaytib chiqadi; u sun’iy egalik berish uchun ishlatilmadi. Native hisoblar to‘p egaligini aniqlaydi.
- Yaqin jismoniy to‘qnashuvda haqiqiy pressing himoyachisining tackle mahorati hisobga olinadi, raqibning avtomatik 0.4 egalik bonusi shu duelga berilmaydi. Hisob p1/p2 almashtirilganda simmetrik; balans, tezlik, gavda yo‘nalishi, foul va boshqa mavjud to‘qnashuv qismlari saqlangan.

## Faol futbolchi halqasi

Halqa va shevron faol inson futbolchisi ostida hujumda ham, himoyada ham chiziladi. Stik faol bo‘lsa, yo‘nalish uning joriy XY qiymatidan olinadi; kichik/nol yoki noto‘g‘ri qiymatda dvijokning haqiqiy quaternion gavda yo‘nalishi ishlatiladi. Oddiy holat va hujum ko‘k-biryuza, faol pressing yashil, yordamchi futbolchi sariq. Bir futbolchining bir necha mesh bo‘lagi qo‘shimcha halqa hosil qilmaydi.

XY bitta atomik paketda simulyatsiya tomonidan e’lon qilinadi va HUD cheklovidan oldin yangilanadi. Render oqimi kontroller holatini to‘g‘ridan-to‘g‘ri o‘qimaydi. Belgilar mavjud chuqurlik tekshiruvi va shaffof markazli shader orqali chiziladi.

## Saqlangan kamera va sifat

2026.20.2 kamerasi, beton tribuna oldida qolish chegarasi, silliq egalik kuzatuvi, VBO avlod keshi, Java/HUD cheklovlari va gamma ishlovi saqlangan. Barcha resurslar, stadion geometriyasi, teksturalar va sifat sozlamalari bazaga nisbatan baytma-bayt bir xil.

Hujjatda qaytarilgan “tribuna pikselining 92 foizida qo‘shni portretlarni tashlash” taklifi yana qo‘llanmadi. Amaldagi formula qo‘shni odamlarni keng joyda ustma-ust chizadi; taklif tana/qo‘l qismlarini kesishi mumkin. Shu sabab odamlarga tegishli namuna olish va ularning soni saqlangan.

## Tekshiruvlar

- **O‘tdi:** 2424 ta analog yo‘nalish/tezlik holati; yaqin to‘pda stik yo‘nalishi, analog yurish va release, buferlangan zarba, pauza/set-piece, ushlangan/baland/uzoq to‘p himoyalari.
- **O‘tdi:** haqiqiy `GetBallControlVector` hamda eski 2026.20.2 funksiyasining 256 ta taqqoslashi. Oddiy AI va pas qabul qilish natijasi saqlangan; boshlang‘ich/oxirgi animatsiya kadrlari, tezliklar, balandlik va masofalar tekshirildi. Deterministik yaqin-raqib namunasi: eski kontakt 2.9910 m/s, yangi 1.6819 m/s. Bu telefondagi to‘p masofasi o‘lchovi emas.
- **O‘tdi:** haqiqiy pressing va helper muddati, Match-Up farqi, charchagan futbolchi tezlik chegarasi, Interfere/BallControl buyrug‘i, kontakt va tegish yozuvi, native bumpy aralashmasi, yelkama-yelka hisobining simmetriyasi. Tegish tugamagan animatsiya himoyasi saqlangan.
- **O‘tdi:** ishlab chiqarishdagi marker geometriyasi uchun 24 yo‘nalish, quaternion fallback, dead zone/noto‘g‘ri qiymat, hujum/himoya/helper rangi, mesh dublikatlari va tanlanmagan ID holatlari. Haqiqiy shaderda ko‘k hujum halqasi, shaffof markaz, helper va forward/HDR chuqurlik tekshiruvlari ham o‘tdi.
- **O‘tdi:** avvalgi native kirish, trap/qabul, pas/zarba, bufer, pressing ustuvorligi, besh qiyinlik, liga/kubok/CL saqlanishi, davom ettirish, statistika, audio va tanaffus taqdimoti regressiyalari. Shader/gazon/crowd sifat sinovlari ham o‘tdi.
- **O‘tdi:** barcha Java manbalari, ko‘p barmoq, hayot sikli, menyu chizilishi, qiyinlik variantlari va bo‘sh holatda geometriya keshi; ARM64 va ARM32 kutubxonalari joriy manbadan yig‘ildi.
- **O‘tdi:** APK sinovlardan keyin yig‘ildi. Imzo, ZIP alignment, 2026.20.3 / 26, haqiqiy ilova ID, ikkala arxitektura, aynan joriy native kutubxonalar va shader/stadion/resurs hash’lari tekshirildi.

**APK SHA-256:** `66a57d71c3d1b2bf94ec94b3b89b3df65ffb1d4b6f6ca0d874c4465ca62141f9`

Asl 460 yozuvli model/animatsiya nazorati qayta yozilmadi. Faqat `GetBallControlVector` fayli va tekshirilgan requeue qismi uchun ikkita alohida hash ruxsati berildi. Yangi scope sinovi original 2026.20.2 nusxalariga qarshi boshqa funksiyalar, pas/zarba/trap, to‘qnashuvning qolgan qismi, kamera va barcha resurslarni tekshiradi. 1473 mavjud fayldan 1464 tasi bir xil, 9 ta oldindan sanalgan fayl o‘zgargan. Yangi `mobilemarker.hpp` haqiqiy ishlab chiqarishdagi geometriya sinovida ishlatiladi.

## Amaliy chegara

Telefon ulanmagan. Bu tekshiruvlar haqiqiy manbadan olingan C++ usullarini dvijok matematikasi va deterministik obyektlar bilan, shaderlarni esa SwiftShader/WebGL muhitida bajaradi. To‘liq telefondagi uchrashuv va barmoq bilan o‘ynash hissi tekshirilmadi. **eFootball bilan aynan bir xil hissiyot, kafolatli to‘p olish yoki 60 FPS va’da qilinmaydi.** 0.38–0.55 m doimiy to‘p masofasi ham o‘lchangan natija sifatida keltirilmaydi.

Yakuniy APK debug imzoli. Oldingi 2026.20.1 va 2026.20.2 fayllari alohida saqlangan. Jurnallar va yuborilgan talab nusxasi: `evidence/repair_2026_20_3/`.

## Qayta tekshirish va oxirida APK yig‘ish

```powershell
./project/tests/verify_dribble_press.ps1 -Zig C:/path/to/zig.exe
./project/tests/verify_repair.ps1 -Zig C:/path/to/zig.exe -HostOnly
./project/verify_mobile.ps1 -Abi arm64-v8a
./project/verify_mobile.ps1 -Abi armeabi-v7a
./project/build_verified_apk.ps1
./project/tests/verify_apk.ps1
```

JDK 17, Android SDK 34, NDK 23.1.7779620, CMake 3.22.1, Node va Zig 0.13 ishlatilgan. Shader tekshiruviga Microsoft Edge kerak. Eski muallif ZIP papkalari testlarni bajarish uchun talab qilinmaydi.
