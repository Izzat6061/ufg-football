# UFG Football 2026 — 2026.20.4 / 27

2026-10-17. Asos: tekshirilgan 2026.20.3 / 26 manbalari. Yangi talab: `Codex Dribbling Pressing Efootball Prompt (1).md` (SHA-256: `3ada1fae6e705585e17922c74eea70ec378660839c88045b6665055881916a61`). Avvalgi reliz fayllari alohida saqlangan.

## Nima aniqlandi

Hujjatdagi tashxislar manba bilan solishtirildi. Kamera avvalgi tuzatishda 33 m / 27° edi; 42–46 m haqidagi ma’lumot eskirgan. Jonli zarba yo‘lida `MobileShotVelocity` allaqachon olib tashlangan edi. Hujjatda tilga olingan `1000016983.mp4` yuborilmagan, video ko‘rilgani da’vo qilinmaydi.

Haqiqiy muammolar: pressing qo‘lda tanlangan himoyachini qayta almashtirishi; Interfere animatsiyasi pas buferini o‘chirishi; sekin tablo eski himoya holatini boshqaruvga qayta yozishi; to‘liq og‘dirilgan yugurish stigi qisqa razrezni uzoqqa yo‘naltirishi; o‘rta sifatdagi tasvir ikkinchi marta kichraytirilishi.

## Tuzatilgan holatlar

- **Kamera va aniqlik.** Standart masofa 34 m, balandlik 14.5 m, FOV 22°. Sozlamalar: 31–38 m, 13.5–17 m, 21–24°. Kamera tribuna oldida Y ≥ −54 m da qoladi; pastga qarash burchagi to‘pga mos hisoblanadi. Tor rakurs sinovida tez to‘p ekrandan chiqishi topildi va tuzatildi: zarur bo‘lgandagina eng kichik kadr tuzatishi qo‘llanadi. Oddiy yurishda silliq kuzatuv saqlanadi. Futbolchilarning doimiy «30% kattalashishi» o‘lchangan natija sifatida keltirilmaydi.
- **Tasvir o‘lchami.** Yuqori sifat 3200×1440, o‘rta 2400×1080, yengil 1440×720 gacha; ekran kichik bo‘lsa sun’iy kattalashtirilmaydi, nisbat saqlanadi. Renderer sirtni qayta kichraytirmaydi. 3200×1440 — QHD+, haqiqiy 3840×2160 4K emas. Yuqori sifat GPU yukini oshiradi.
- **Gazon.** O‘sha haqiqiy surat ikki masshtabda ishlatiladi. Anizotropiya qurilma imkoniyati bilan cheklanib 16× gacha oshirildi. UV izining yo‘nalishdan mustaqil hisobi va mikroqatlamning 2.75× masshtabi uzoq mayda naqshni so‘ndiradi. Filtr imkoniyati past qurilmada konservativ cheklov saqlanadi. Oq chiziq, crowd va boshqa materiallar surat bilan bo‘yalmaydi; surat faylining o‘zi o‘zgarmagan.
- **Almashtirish → pressing.** Pressing tanlangan himoyachini saqlaydi. Faqat yangi bosishda, oxirgi almashtirishdan 5 soniyadan ko‘p o‘tgan, joriy o‘yinchi 20 m dan uzoq va boshqa himoyachi 6 m dan yaqin bo‘lgandagina yordamchi avtomatik almashtirish mumkin. Tugmani ushlab turish almashtirmaydi. Qo‘lda himoyachi tanlashda dvijokning yetib borish vaqti, darvoza tomoni va barqaror ID hisobga olinadi; joriy boshqarilayotgan, nofaol va darvozabon chiqariladi.
- **To‘p olingach pas.** Haqiqiy o‘z kontakti va yaqin to‘p aniqlansa, yakunlangan Interfere/Trap/BallControl pas buferini o‘chirmaydi. Kontakt kadridan kamida 2 kadr keyin pas animatsiyasiga o‘tishga ruxsat beriladi. Pasning haqiqiy tegish vaqti native animatsiyaga bog‘liq. Kontakt tugamagan, pauza, standart vaziyat, maxsus animatsiya, ushlangan/uzoq/eskirgan to‘p himoyalari saqlangan. Kontakt oynasi 650 ms, buyruq buferi ko‘pi bilan 2 s. O‘z driblingi kiruvchi pas uchun OneTouch buferini qurollantirmaydi.
- **Boshqaruv holati.** Tugmalar tezkor native holatdan foydalanadi; sekin tablo uni bosib ketmaydi. To‘p olinganida ushlab turilgan «almashtirish» barmog‘i yangi qisqa pasga o‘tadi, pas qo‘yib yuborishda bir marta yuboriladi. Tayyor pas impulsi asl tugash muddatini saqlaydi. Yugurish va stik saqlanadi.
- **Qisqa pas va razrez.** Qisqa bosish yaqin sherikka, ushlab turish uzoq sherikka ustunlik beradi. To‘liq yugurish stigi razrez masofasiga atigi 8% ta’sir qiladi; qisqa bosishdagi mo‘ljal 9.54 m. 14 m dan yaqin yuguruvchi uchun oldinga tashlash chegaralangan. Yo‘lda turgan himoyachini chetlab o‘tish sinovi yangi masofa ustuvorligi bilan birga saqlandi.
- **Zarba.** Touch boshqaruvida stik bazaviy nishonni raqib darvozasi ichida tanlaydi; nol stik markazga yo‘naladi. Shkala 460 ms’da to‘ladi, tozalash zarbasi 650 ms bo‘lib qoladi. Kuch funksiyasi 0.56…0.98; oyoq/to‘p kichik siljishining kuch jarimasi yumshatildi, kuchli oddiy touch zarbasi kuchaytirildi. Dvijokning jismoniy kuch, texnika, animatsiya chegarasi, to‘p tezligi bonusi, murakkablik, tabiiy xato va aylanishi saqlanadi. Shu sabab har bir haqiqiy zarba albatta darvozaga kirishi yoki bitta qat’iy tezlikda uchishi kafolatlanmaydi. AI va jismoniy kontrollerning zarba natijalari avvalgi kod bilan taqqoslandi.

## Bajarilgan tekshiruvlar

- **O‘tdi:** aniq recovery funksiyalari: haqiqiy o‘z tegishi, 650 ms chegara, kontakt kadridan +2 kadr, 2 s bufer, noto‘g‘ri/o‘zga/uzoq/ushlangan to‘p, pauza, standart vaziyat va maxsus animatsiya himoyalari.
- **O‘tdi:** haqiqiy aim funksiyasida 1296 ta touch yo‘nalishi darvoza tekisligida ustunlar ichida; jismoniy kontroller uchun 3888 ta avvalgi natija aynan saqlangan. Bu bazaviy nishon tekshiruvi, tabiiy xatoli yakuniy zarbalarning kafolati emas.
- **O‘tdi:** haqiqiy GetShotVector bilan 972 ta qurilma/AI, zarba turi, kuch ko‘rsatkichi, yugurish tezligi, oyoq siljishi va tasodifiylik taqqoslashi. Native kuch/animatsiya chegaralari va aylanish saqlangan. Deterministik kuchli, siljigan oyoq namunasidagi eng kichik oshish 5.92 m/s. Eng tez sinov natijasi 51.30 m/s bo‘ldi: dvijokning kirib kelayotgan to‘p tezligi bonusi saqlangani sabab 36–44 m/s qat’iy chegara sifatida da’vo qilinmaydi.
- **O‘tdi:** native yetib borish hisobida himoyachi tanlash, teng natijada ID, ikki darvoza tomoni, joriy/GK/nofaol o‘yinchini chiqarish; pressingning 5 soniya va masofa chegaralari.
- **O‘tdi:** yaqin/uzoq qisqa pas va razrez, to‘liq stikda 9.54 m mo‘ljal, yaqin yuguruvchiga chegaralangan uzatish, raqib bilan to‘silgan yo‘lak, kichik stik xatosi, ikki hujum tomoni va barqaror sherik tanlash.
- **O‘tdi:** Java manbalari va ekran regressiyalari; held Switch → Pass, bitta release impulsi va asl tugash muddati, stik/yugurish saqlanishi, hujumdan himoyaga o‘tish, 460/650 ms shkalalar, QHD/FullHD/yengil o‘lcham va ekran nisbati.
- **O‘tdi:** dvijokning haqiqiy proyeksiya matritsalari bilan 2700 statik va 11160 harakatdagi kamera holati, tez va baland to‘p, yaqin/uzoq qanot, turli ekranlar; stadiondagi 450 ko‘rish chizig‘i. Bo‘sh holatdagi 1000 kadr geometriyani qayta yubormadi.
- **O‘tdi:** haqiqiy shaderda 80 ta aylantirilgan/qiyshaytirilgan UV va 1/2/4/8/16× filtr holati; maksimal float xato 1.22e-4. Haqiqiy gazon suratining yaqin va qiya detali, uzoq detalning to‘liq so‘nishi, oq chiziq va boshqa materiallarning izolyatsiyasi. Crowd/marker/gamma va render yo‘llari regressiyalari ham o‘tdi.
- **O‘tdi:** avvalgi 2424 analog dribling holati, 256 kontakt/AI/qabul taqqoslashi, 24 marker yo‘nalishi; native touch kirishi, OneTouch, to‘p kuchlari, liga/kubok/CL davom ettirish va saqlanishi, statistika, audio va tanaffus regressiyalari.
- **O‘tdi:** ARM64 va ARM32 joriy manbadan yig‘ildi; keyin APK yig‘ildi. Imzo, alignment, 2026.20.4 / 27, ilova ID, ikkala ABI, joriy .so fayllari va shader/gazon/stadion/resurs hash’lari tekshirildi.

**APK SHA-256:** `c11c4969792664f0899e5f7c4298abb77af1aa6b5d8d82eeb749f0a30c42d1f6`

Asl 460 yozuvli animatsiya/model/ball-solver himoya ro‘yxati qayta yozilmadi: SHA-256 `b5bbd3caf83b0661411899f95b7bcbee6e9b9b00318e0ebbe05eb1b1c4e0d4c2`. V20.3 dribling o‘zgarishlari va V20.4 dagi yagona `GetShotVector` o‘zgarishi alohida ruxsat ro‘yxatlari orqali tekshiriladi. V20.3 ning 1474 asosiy fayli bilan taqqoslashda 1456 fayl aynan saqlangan, 18 asosiy fayl o‘zgargan. Shaderning upstream nusxasi ham sinxronlangan. Statistika, musobaqa saqlanishi, modellar, kliplar va asosiy to‘p integratori almashtirilmagan.

Jurnallar va talab nusxasi: `evidence/repair_2026_20_4/`. Manba farqlari va SHA-256: `V20_4_CHANGED_FILES.json`. Eski `licenses/modified_files.json` oldingi 2026.20.0 tarixi bo‘lib qoladi; joriy o‘zgarishlar alohida ro‘yxatda.

## Amaliy chegara

Android telefon ulanmagan. C++ tekshiruvlari haqiqiy funksiyalarni dvijok matematikasi va deterministik o‘yin/animatsiya obyektlari bilan ishlatadi. Shaderlar kompyuterdagi WebGL/SwiftShader muhitida, jumladan o‘sha gazon suratining sinov mip’i bilan bajarildi. Bu to‘liq telefon uchrashuvi yoki FPS o‘lchovi emas. Telefonda boshqaruv hissi, qizish va uzoq o‘yindagi ishlash hali tekshirilmagan; 60 FPS va’da qilinmaydi. APK debug imzoli.

## Qayta tekshirish, oxirida APK yig‘ish

```powershell
./project/tests/verify_finish.ps1 -Zig C:/path/to/zig.exe
./project/verify_mobile.ps1 -Abi arm64-v8a
./project/verify_mobile.ps1 -Abi armeabi-v7a
./project/build_verified_apk.ps1
./project/tests/verify_apk.ps1
```

JDK 17, Android SDK 34, NDK 23.1.7779620, CMake 3.22.1, Node va Zig 0.13 ishlatilgan. Shader tekshiruviga Microsoft Edge kerak. Oldingi muallif ZIP fayllari testlarni ishlatish uchun talab qilinmaydi.
