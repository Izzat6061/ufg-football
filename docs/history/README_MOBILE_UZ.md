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

# UFG Fotball 2026 — Native Android v14

Joriy versiya: **2026.14.0 / 17**. Eng yangi o‘zgarishlar va haqiqiy telefon o‘lchovlari: [V14_MODELS_GPU_TURF.md](V14_MODELS_GPU_TURF.md).

Joriy loyiha C++/SDL2/OpenGL ES asosida; match boshqaruvi GLES Canvas orqali, menyular esa native Canvas orqali chiziladi. Yangi Ronaldo, barcha donor modellarining birikma tuzatishlari, GPU skinning, tabiiy gazon filtri, o‘rish chiziqlari va yumshoq yer soyalari V14da kiritilgan. Animatsiya/skelet/Root Motion o‘zgartirilmagan. Musobaqa va mavsumlar uchun V13 hujjati ham saqlangan.

Quyidagi matn V9.3 bosqichining tarixiy tavsifi; joriy funksiyalar uchun V14/V13 hujjatlaridan foydalaning.

## V9.3 tarixiy ma’lumot

Eng yangi tuzatishlar: `V9_3_TOUCH_PRESENTATION.md`.
Gazon o‘zgarishi saqlangan: `V9_2_NATURAL_TURF.md`.
Matchga kirishdagi oldingi yopilish tuzatishi saqlangan: `V9_1_MATCH_CRASH_FIX.md`.
Oldingi mobil o‘zgarishlar: `V9_MOBILE_TUZATISHLAR.md`.

Bu loyiha Android NDK, C++, SDL2 va OpenGL ES asosida ishlaydi. Mobil menyu va boshqaruv Android Canvas bilan chiziladi; Unity va yangi tashqi kutubxona qo‘shilmagan.

Asosiy bo‘limlar: O‘yin, Karyera, Musobaqalar, Jamoa va Sozlamalar. Menyu PES 2013 hamda zamonaviy eFootball mobil interfeysidan ilhomlangan. Mavjud liga, karyera, taktika va jamoa funksiyalari o‘chirilmagan. Asosiy jamoa Sozlamalarda tanlanadi va keyingi tezkor uchrashuvlarda saqlanadi.

Jamoa oynasida markaziy maydon, futbolchi ismi, pozitsiyasi, dvijok atributlaridan hisoblangan reytingi va quvvat chizig‘i ko‘rinadi. Zaxira alohida panelda ochiladi. Uchrashuv pauzasida Tarkib orqali beshtagacha haqiqiy almashtirish qilish mumkin.

Hujum boshqaruvi: Pas, Kesma pas, Zarba, Sprint. Himoya: Almashtirish, Podkat, To‘sish, Sprint/Press. Tugmalar to‘p egasi va maydon holatiga qarab almashadi. Joystick 360° ishlaydi, 4% markaziy zona va yaqin dribling uchun keng analog oraliqqa ega. Pas jamoadoshga yo‘naltiriladi; bosib qo‘yib yuborilgan zarba quvvati qaytadan yig‘ilmaydi. To‘p yo‘qotilganda bosib turilgan sprint uzilmaydi.

Uchrashuv boshida 20 soniyalik stadion ochilishi, ikki muxlislar guruhi, jamoalar kadri va o‘yin kamerasiga uzluksiz o‘tishdan iborat taqdimot ishlaydi. Uni “O‘TKAZISH” bilan xavfsiz tugatish mumkin; hakamning start mantiqi buzilmaydi va taqdimot paytida o‘yin tugmalari yashiriladi. Tablo chap yuqori chekkada, ofsayd yozuvi ixcham. Futbolchi tagidagi eski dumaloq belgi olib tashlangan; boshqarilayotgan futbolchi ismi ustida kichik ko‘k-yashil nuqta ko‘rinadi. Match tugaganda statistika stadionning o‘zida ochiladi.

Stadion muxlislari donor loyihadagi mobil usulga mos gibrid tizimga o‘tkazilgan: orqa tribunadagi minglab muxlislar 8×4 animatsion atlas orqali GPU’da guruhlab chiziladi, old qatorda esa grafik sifatiga qarab 8/12/16 ta donorning haqiqiy Lewis modeli ishlaydi. Uning donor animatsiyalari GPU pozitsiya teksturasidan olinadi; har bir muxlis uchun CPU Animator yoki kollayder yaratilmaydi. Unumdorlikning haqiqiy chegarasi telefondagi profiler bilan aniqlanadi.

Standart o‘yin kamerasi avvalgisidan pastroq va yaqinroq balansga keltirilgan: futbolchilar juda kichrayib ketmaydi, maydonning zarur qismi esa ko‘rinishda qoladi.

Gazonning mavjud o‘t detallari saqlangan, Android uchun asosiy material tabiiyroq to‘q yashil qilingan. Faqat haqiqiy maydon materialida ko‘k tuman va ortiqcha yaltiroqlik kamaytirilgan; yashil pikselga qarab ishlaydigan rang filtri olib tashlangan. 5,5 m o‘rim yo‘llari yumshoq o‘tishga ega. Oq chiziqlar alohida qatlam sifatida saqlangan. Yangi post-processing, geometriya, tekstura namunasi, real-time light yoki shadow pass qo‘shilmagan.

Kirishda foydalanuvchi bergan stadion fonida UFG belgisi elektr ovozi bilan 3,6 soniya ko‘rinadi. Keyin Ronaldo posteri qo‘shimcha yozuvsiz ochiladi. Birinchi tegish pastki yuklanish panelini, ikkinchi tegish menyuga silliq o‘tishni ishga tushiradi. Android 12+ tizim splashidagi eski sariq belgi shaffof resurs bilan olib tashlangan; launcher ikonka o‘z holida qoladi.

Sozlamalarda 30/60 FPS va Yengil/Muvozanatli/Yuqori grafika tanlovi bor. Standart holat 60 FPS va Yuqori sifat. Past sifat faqat foydalanuvchi tanlaganda ishlaydi.

## Yig‘ish

ZIPni to‘liq oching va Android Studio’da `project` papkasini oching. Ishlatilgan muhit: JDK 17, Android SDK 34, CMake 3.22.1 va NDK 23.1.7779620. Native manbalar `deps` va `upstream` ichida. Mahalliy `local.properties` ZIPga kiritilmagan.

Oddiy build: `project` ichida `gradlew.bat :app:assembleDebug`. Tekshirilgan ikki arxitekturali build uchun ARM64 va ARM32’da `verify_mobile.ps1`, so‘ng `build_verified_apk.ps1` ishlatiladi.

APK alohida beriladi va source ZIP ichiga kiritilmaydi. O‘zgargan fayllar `CHANGED_FILES.md`, batafsil natijalar `TEKSHIRUV.md` ichida.
