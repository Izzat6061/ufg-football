# 2026.20.17 — xariddan keyingi 3D taqdimot va match kirishi

Futbolchini bozorda bosish ma'lumot oynasini ochadi. Asl 3D chiqib kelish taqdimoti faqat xarid muvaffaqiyatli saqlangandan keyin bir marta boshlanadi. Ronaldo personajining yo'qolgan qorachig'i asl ko'z UV koordinatalarini to'g'ri takrorlash bilan tuzatildi; model va tekstura baytlari saqlandi.

Kamera joriy v20.16 sozlamasidan 1.5% pasaytirildi: standart 20.0 m → 19.7 m. Match kirishi: 70 m tepadan ravon tushish, jamoa logolari/nomlari/VS banneri, burchakdagi sekin kamera ustida haqiqiy asosiy tarkib kartochkalari, keyin jonli kameraga ravon o'tish. Muxlislar portret kadrlari olib tashlandi.

Bu alohida loyiha nusxasi foydalanuvchining yangi v20.16 manbasiga asoslanadi; avvalgi v20.8 yoki boshqa chat loyihasi ustiga yozilmagan. Telefon ulanmagan, jonli qurilma/GPU/FPS sinovi bajarilmagan. Ko'z taqqoslash rasmlari haqiqiy model, pose va teksturaning kompyuterdagi offline chizmasidir. Quyidagi bo'limlar eski versiyalar tarixidir.

# 2026.20.8 yangilanishi

Joriy versiya: **2026.20.8 / 31**. Kameraning asosiy balandligi 13.8 metrga tushirildi, kuzatish yumshoq va maydon chetida pas variantlari ko'rinishi tekshirildi. Gazon va boshqaruv tugmalari prompt bo'yicha yangilandi. Avvalgi yakka futbolchining burchakka yugurib SIUU qilishi saqlandi.

Xonaga ulanish uchun **ikkala telefonga aynan shu APK**ni o'rnating. Bir telefon hotspot ochadi, ikkinchisi unga ulanadi. Mezbon “Игра в комнате” orqali xona yaratadi; do'sti qidiruvdan tanlaydi yoki mezbon ekranidagi mahalliy IP ni kiritadi. Ikkala tarkib tayyor bo'lgach mezbon o'yinni boshlaydi. Qidiruv endi takroriy oynalar ochmaydi; ulanish bosilgani, kutish va xato sababi ko'rinadi. Shaxsiy tarkib, zaxira, transfer va qarz mantiqi saqlandi.

Qurilma ulanmagan: ikki telefondagi jonli Wi-Fi o'yini va telefon FPS o'lchanmadi. Kompyuterda haqiqiy TCP/UDP, asl xona hodisalari, kamera matritsalari, ekran tugmalari va shader tekshiruvlari bajariladi. APK manba kutubxonalari/aktivlar bilan solishtiriladi. ZIP foydalanuvchining oldingi ko'rsatmasiga binoan keyinga qoldirilgan.

# 2026.20.7 yangilanishi

Joriy versiya: **2026.20.7 / 30**. Menyuda “Игра в комнате”: bir hotspot yoki Wi-Fi orqali 1 vs 1. Ikkala telefonga bir xil APK o‘rnating. Mezbon xona ochadi, do‘sti unga ko‘rsatilgan mahalliy IP orqali ulanadi; mezbon “Начать матч” ni bosadi. Avtomatik qidiruv ham mavjud.

Transfer uchun karyera shart emas. Xarid zaxiraga tushadi; tarkibni o‘zingiz belgilang. Pul yetmasa, balans manfiy bo‘ladi va klub qarzga kiradi. Saqlangan asosiy tarkib va zaxira xonaga uzatiladi. Bu birinchi LAN versiyasida tarkibni o‘yindan oldin tanlang; o‘yin ichida almashtirish yopilgan.

Joystikni yugurish yo‘nalishiga oldinga tortib, sprintni tez 3 marta bosing — kuchli to‘p surish. 1–2 bosish yoki ushlab turish — oddiy tezlanish. Uch bosish oralig‘i har safar 280 ms dan qisqa bo‘lishi kerak. Yo‘nalish yoki to‘pga egalik o‘zgarsa, sanash yangilanadi.

Grafika sifati pasaytirilmadi; eski 30 FPS cheklovi bir marta 60 ga o‘tkaziladi. Keyin sozlamada qo‘lda 30/60 tanlash saqlanadi. Qurilmadagi haqiqiy FPS va ikki telefon orasidagi jonli o‘yin qurilma ulanmagani sababli o‘lchanmadi. Sinovlar va aniq chegaralar: [REPAIR_2026_20_7_UZ.md](REPAIR_2026_20_7_UZ.md). Quyida avvalgi versiyalar tarixi.

# 2026.20.6 yangilanishi

Joriy versiya: **2026.20.6 / 29**. Muvozanatli 17 m kamera va faqat gol muallifining burchak tomon yengil yugurib Siuuu qiladigan uzluksiz taqdimoti. Quchoqlash va raqib reaksiyalari olib tashlandi. Batafsil: [REPAIR_2026_20_6_UZ.md](REPAIR_2026_20_6_UZ.md). Farqlar: V20_6_CHANGED_FILES.json. Haqiqiy mocap klipi qo‘shilmadi, telefon FPS o‘lchovi yo‘q. Quyidagi ma’lumot avvalgi versiyalar tarixi.

# 2026.20.5 yangilanishi

Joriy versiya: **2026.20.5 / 28**. Kamera standart balandligi 28 m, silliq kuzatuv, takroriy animatsiya/UI ishlari, tasvir va to‘rt bosqichli gol sahnasi: [REPAIR_2026_20_5_UZ.md](REPAIR_2026_20_5_UZ.md). Oldingi gameplay tuzatishlari saqlangan. Joriy farqlar: `V20_5_CHANGED_FILES.json`. Telefon FPS o‘lchovi olinmagan. Quyidagi matn tarixiy ma’lumot.

# 2026.20.4 yangilanishi

Joriy versiya: **2026.20.4 / 27**. Kamera, tasvir aniqligi, himoyachi almashtirish, kontaktdan keyingi pas, yaqin pas/razrez va zarba: [REPAIR_2026_20_4_UZ.md](REPAIR_2026_20_4_UZ.md). Joriy farqlar: `V20_4_CHANGED_FILES.json`. Quyidagi matn tarixiy ma’lumot.

# 2026.20.3 yangilanishi

Joriy versiya: **2026.20.3 / 26**. Dribling, pressing, faol futbolchi halqasi va tekshiruvlar: [REPAIR_2026_20_3_UZ.md](REPAIR_2026_20_3_UZ.md). 2026.20.2 kamera va kesh tuzatishlari saqlangan. Quyidagi matn tarixiy ma’lumot.

# 2026.20.2 yangilanishi

Joriy versiya: **2026.20.2 / 25**. Kamera va ortiqcha chizish tuzatishlari, sinov dalillari hamda telefon o‘lchovi chegarasi: [REPAIR_2026_20_2_UZ.md](REPAIR_2026_20_2_UZ.md). Oldingi gameplay tuzatishlari saqlangan. Quyidagi matn tarixiy ma’lumot.

# 2026.20.1 yangilanishi

Joriy tuzatishlar, tekshiruvlar va amaliy chegaralar: [REPAIR_2026_20_1_UZ.md](REPAIR_2026_20_1_UZ.md). Versiya kodi 24. Quyidagi matn avvalgi yetkazib berish tarixidir.

# UFG Fotball 2026 v7 — texnik hisobot

Bu fayldagi telefon o‘lchovlari tarixiy v7 natijalaridir. Joriy v9 tuzatishlari va sinov chegaralari `V9_MOBILE_TUZATISHLAR.md` da. v9 uchun telefon FPS o‘lchovi olinmagan.

Sana: 2026-10-15. Manba: foydalanuvchi bergan `UFG_Fotball_2026_Mobile_v6_Optimized_Source.zip`. Asl ZIP o‘zgartirilmagan; ish alohida v7 nusxasida bajarildi.

## Natija

Mobil boshqaruv, menyu, tarkib, match taqdimoti, natija paneli, yoritish, audio va kadr chiqarish optimallashtirildi. Original to‘p fizikasi, pas va zarba fizikasi, AI qarorlari, dribling, first-touch, darvozabon, yugurish animatsiyalari, 3D modellar, stadion geometriyasi, liga/karyera ma’lumotlari va asosiy kamera framing parametrlari saqlandi.

### Boshqaruv

- Joystick 360°, barmoq ortidan ko‘chadigan markaz, 7,5% dead zone va multitouch bilan ishlaydi. 70% foydali yurishda to‘liq yugurish qiymatiga yetadi; native filtr ikki 100 Hz tick ichida 97% ga chiqadi.
- To‘p egasi almashganda joystick va bosib turilgan sprint saqlanadi. Boshqa kontekst tugmalari xavfsiz bo‘shatiladi.
- Hujum: Pas, Kesma pas, Zarba, Sprint. O‘z yarmida Zarba o‘rnida Uzoqlashtir. Himoya: Almashtirish, Podkat, To‘sish, Sprint/Press.
- Pas/Kesma pasni tepaga yoki pastga surish mavjud baland pas variantlarini yuboradi. Yon tomonga surib ushlash native tayyorlash vaqtini beradi. Zarba tepaga — mavjud chip kombinatsiyasi; pastga — mavjud finesse kombinatsiyasi. Pressni tepaga surish mavjud jamoaviy bosim buyrug‘ini qo‘shadi. Yangi Konami fizikasi yaratilmagan.
- Kuch indikatori saqlandi. Boshqarilayotgan futbolchining ismi va tagida kichik ingichka oval belgi chiziladi.

### Menyu va tarkib

- Besh asosiy bo‘lim: O‘yin, Karyera, Musobaqalar, Jamoa, Sozlamalar. Uy sahifasidagi ortiqcha “Bosh menyu” yozuvi olib tashlandi. Brending hamma joyda `UFG Fotball 2026`.
- Tarkib oynasi markaziy maydon va ixcham futbolchi kartalari bilan qayta yozildi. Kartada haqiqiy ism, pozitsiya, quvvat va reyting bor. Reyting original dvijokdagi 22 atribut, yosh rivojlanish formulasi va holat koeffitsiyentining o‘rtachasidan olinadi; bu Konami rasmiy reytingi emas.
- Zaxira alohida ochiladigan panelda. Keraksiz “Futbolchini ushlab suring” matni olib tashlandi. Jamoa tanlash Tarkibdan Sozlamalardagi “Asosiy jamoa”ga ko‘chirildi.
- Boshlang‘ich tarkib foydalanuvchi sozlamasida saqlanadi. Pauzadagi Tarkib orqali 11 faol futbolchini saqlagan holda beshtagacha almashtirish mumkin; maydondan chiqqan futbolchi qayta kiritilmaydi.

### Taqdimot, tablo va kirish

- Match yuklashda aylanadigan indikator va jamoalar chiqadi. Maydonda donor oqimiga mos 20 soniyalik stadion–muxlislar–jamoalar–broadcast taqdimoti ishlaydi; uning ustida boshqaruv tugmalari chizilmaydi. “O‘TKAZISH” hakamning normal kickoff handoff’ini saqlaydi.
- Tablo chap yuqori chekkaga surildi. Ofsayd xabari ixcham panelga aylantirildi. Match tugaganda statistika stadion tasviri ustida chiqadi.
- Pasda kameraning sakrashiga sabab bo‘lgan receiver follow Android’da olib tashlandi; kamera to‘pni yumshoq kuzatadi. Standart balandlik, masofa va FOV mobil broadcast ko‘rinishiga balans qilindi.
- Android 12+ tizim splashidagi sariq ikonka yashirildi. Launcher ikonka foydalanuvchi bergan IMG_2400 asosida saqlangan. Keyin 3,6 soniyalik UFG/electric cue va toza Ronaldo poster oqimi ishlaydi.

### Gazon va unumdorlik

Original tekstura saqlangan. Mobile shaderning soyadagi fill qismi `0.76 + 0.24·dot`; yashil piksellardagi oqarib-ko‘karish kichik chroma mask bilan pasaytiriladi. Oqartirish, neon rang, yangi post-processing, qo‘shimcha chiroq yoki shadow pass yo‘q.

Tribuna uchun donor usulidagi gibrid render qo‘shildi: orqa qatorlar bitta 8×4 atlasdan GPU vaqt indeksi bilan animatsiya qilinadi; faqat 4/6/8 ta yaqin 3D muxlis CPU’da yengil transform oladi. To‘liq stadionga Animator, kollayder va real-time shadow qo‘shilmadi.

Asosiy topilgan og‘irliklar: skelet matritsasini vertexlar uchun qayta hisoblash, animatsiyalangan mesh massivlarini nusxalash, scheduler signal tartibi, millisekundli frame pacing va audio callback’dagi ortiqcha ish. Quaternion natijasi va PCM natijasi alohida ekvivalentlik testlari bilan tekshirildi.

Redmi Note 10 Pro M2101K6P, Android 13, Yuqori/60 FPS, beshta almashtirishdan keyingi 25,734 soniyalik haqiqiy SurfaceFlinger o‘lchovi:

| Ko‘rsatkich | Natija |
|---|---:|
| Chiqarilgan FPS | 59,963 |
| Median frame | 16,666 ms |
| p95 frame | 16,698 ms |
| p99 frame | 16,764 ms |
| 50 ms dan uzun frame | 0 |
| Simulyatsiya | 100,0 Hz |
| GPU / frame | 7,033 ms |
| Audio callback | 0,0197 ms |

Bu alohida debug sinov paketi bilan o‘lchandi; foydalanuvchining asl o‘yin paketi va saqlovlari almashtirilmadi. Xom natija `evidence/v7_advanced_after_subs/summary.json` da. Bir telefon natijasi barcha telefonlarga kafolat emas.

## Tekshiruvlar

- ARM64 va ARM32 native C++ build muvaffaqiyatli.
- Java/Canvas kompilyatsiyasi va to‘rtta ekran nisbatidagi layout testlari o‘tdi.
- Host input testi: 360° yo‘nalish, sprint, pas, zarba, podkat, almashtirish, tez tap va lifecycle.
- Telefonda: asosiy jamoani Sozlamalarda saqlash, boshlang‘ich tarkib, zaxira paneli, beshta almashtirish, limit, qayta kirishni bloklash, pauza/resume, VS, futbolchi belgisi, real natija paneli.
- 28 shader kombinatsiyasi, compact render pipeline, locale, ikonka va startup tekshirildi.
- Yangilangan `mobile.frag` va `simple.vert` WebGL2/ES moslik tekshiruvida barcha 28 kombinatsiyada link bo‘ldi; crowd atlas filiali ham shu build ichida tekshirildi.
- Yangi matcholdi UI va boshqaruv regressiya testlari o‘tdi. Yakuniy Android build ARM64 va ARM32 uchun muvaffaqiyatli yig‘ildi.
- 723 himoyalangan v6 fayli tekshirildi. 716 tasi byte-identical; 7 tasi faqat chegaralangan render cache, Android camera follow, touch input va `UFG_MOBILE_LINEUP` bloklari bilan farq qiladi. Normalizatsiyadan tashqaridagi o‘zgarish aniqlanmadi.
- Yakuniy APK imzosi, zip alignment, SDK, versiya, joriy asset hash va ikkala ABI tekshirildi. APK debug kalit bilan imzolangan o‘rnatish nusxasi; Play Store release kaliti emas.

## Cheklovlar

Oldingi v7 runtime ARM64 Redmi Note 10 Pro’da tekshirilgan; yangi gibrid muxlislar va 20 soniyalik taqdimot uchun bu yetkazishda telefon profiler o‘lchovi olinmadi. ARM32 kompilyatsiya qilindi, lekin ARM32 qurilmada ishga tushirilmadi. To‘liq 90 daqiqalik match, butun karyera mavsumi va uzoq thermal/batareya endurance testi o‘tkazilmadi. Testdagi yakuniy statistika original match oqimining debug tugatish komandasi bilan ochildi; bu to‘liq 90 daqiqalik o‘yin sifatida ko‘rsatilmaydi.

## Yetkazish

- `UFG_Fotball_2026_Mobile_v8_OptimizedCrowd_Debug.apk` — alohida o‘rnatish fayli.
- `UFG_Fotball_2026_Mobile_v8_OptimizedCrowd_Source.zip` — to‘liq manba, `deps`, hujjat va dalillar. APK ZIP ichiga kiritilmaydi.
- To‘liq ro‘yxat: `CHANGED_FILES.md`.
