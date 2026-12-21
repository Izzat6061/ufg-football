# UFG Football 2026 — 2026.20.1 tuzatishlari

Versiya: 2026.20.1, Android versiya kodi: 24.
Manba: foydalanuvchi taqdim etgan `UFG_Fotball_2026_v20_Source_Compact.zip`.

## Tuzatilgan sabablar

- **Pasni qabul qilish:** buferlangan pas yoki zarbadan keyin `BallControl` va `Trap` buyruqlari yana navbatga qo‘shiladi. Inson va AI futbolchisini to‘p oldida sun’iy sekinlashtiradigan qabul qilish almashinuvi olib tashlandi. Bir tegish buferi faqat kirib kelayotgan pasga ulanadi; futbolchining o‘z driblingi uni qurollantirmaydi. Yakunlangan pas/zarba asl dvijok shartida tozalanadi.
- **Joystick va dribling:** barmoq yo‘nalishi normallashtirilib bevosita uzatiladi. 260°/s burilish cheklovi, burilganda tezlikni sun’iy kamaytirish va native harakat/to‘p tegishi ustidan yozishlar olib tashlandi. Touch kirishida to‘liq yugurish 0.50 dan boshlanadi; jismoniy kontrollerda 0.75 chegarasi saqlanadi. Suzuvchi joystick markazi 1.10 radiusdan keyin ergashadi, kichik zona 5%.
- **Animatsiya javobi:** faqat oddiy yurish/yugurish animatsiyasi uchinchi kadrdan boshlab 0.08 radiandan katta yangi yo‘nalishga qayta so‘rov bera oladi. Zarba, trap, to‘p tegish kadri, maxsus holat, pauza va standart vaziyatlar bu yo‘lga kirmaydi. Animatsiya kliplari va Root Motion resurslari tahrirlanmadi.
- **Pressing:** Pressure native faol to‘p olish va magnit yordamiga qaytarildi. Match-Up alohida qoladi: 0.85 m masofa va 1.45 m ichida native faol to‘p olish so‘rovi. Pressure ikkala himoya tugmasi birga bosilganda ham ustun. Ikkinchi himoyachining erta qaytuvchi maxsus ishlovchisi olib tashlandi; native AI pressing mantiqi bajariladi.
- **Pas va zarba:** pas quvvatini qayta kamaytirish, native zarba vektorini almashtirish va qo‘shimcha bir tegish xatosi olib tashlandi. Touch zarbasining boshlang‘ich quvvati 0.32, to‘liq bosishda 1.0; odatiy avtomatik yo‘naltirish 0.75. Native futbolchi atributlari, to‘p kuchlari va aylanish hisoblari saqlanadi. Svaýp bilan loft/cross/clearance boshqaruvi saqlangan.
- **Uchrashuv va qiyinlik:** bosh menyuga “БЫСТРЫЙ МАТЧ” qo‘shildi va uning native boshlash ishlovchisi qaytarildi. Ikkita klub tanlanadi. Tezkor uchrashuv, liga, kubok va Chempionlar ligasida 0 / 0.25 / 0.50 / 0.75 / 1.0 tanlanadi. Standart — 0.25, “Любитель”. Tanlov Android sozlamalariga saqlanadi va native boshlash buyrug‘iga uzatiladi. Noto‘g‘ri boshlash qiymatlari tekshiriladi.

## Tekshiruv tamoyili

Eski V16–V20 scope tekshiruvlari avvalgi ZIP fayllari va muallifning boshqa papkalariga bog‘langan edi. Ularning nusxalari `history/pre_repair_tests/` ichida saqlangan. Joriy tekshiruv foydalanuvchining aynan V20 arxividan o‘zgarishlar kiritilishidan oldin olingan SHA-256 bazasiga tayanadi. Faqat 11 ta aniq ko‘rsatilgan gameplay/kirish/sozlama fayli o‘zgarishi mumkin; qolgan 1458 fayl baytma-bayt tekshiriladi. Alohida 460 yozuvli animatsiya/model/fizika tekshiruvi V20 dagi allaqachon mavjud taqdimotni ham qamrab oladigan qilib yangilangan.

Asosiy boshqaruv testlari qayta yozilgan o‘xshash formula ustida emas, joriy C++ manbasidan avtomatik olinadigan haqiqiy usullar va buyruq bloklari ustida ishlaydi. Dvijok obyektlari o‘rnida deterministik sinov obyektlari qo‘llanadi; bu to‘liq telefondagi uchrashuv o‘rnini bosmaydi.

Qayta tekshirish: JDK 17, Android SDK 34, CMake 3.22.1, NDK 23.1.7779620 va Zig C++ kompilyatori kerak. Loyiha ildizidan `project/tests/verify_repair.ps1 -Zig <zig.exe yo‘li> -BuildApk` buyrug‘i host sinovlari, ikkala ARM yig‘ilishi va oxirida APK tekshiruvini bajaradi. Faqat host sinovlari uchun `-HostOnly` qo‘shiladi.

## Yakuniy natijalar

- **O‘tdi:** asl koddan avtomatik olingan boshqaruv usullari — 48 yo‘nalish/tezlik holati, sakkizta buferlangan pas/zarba va fallback navbati, pressing ustuvorligi, tugagan amalning tozalanishi, xavfsiz retarget, 101 zarba quvvati hamda besh qiyinlik qiymati va noto‘g‘ri kirishlar.
- **O‘tdi:** haqiqiy Android/native kirish xaritasi, 360° yo‘nalish, bir necha barmoq, tez bosish/qo‘yib yuborish, podkat, o‘yinchini almashtirish va hayot sikli.
- **O‘tdi:** gesture/bufer, loft va driven pas traektoriyalari, kesma pas nishonini tanlash, liga/kubok/CL saqlanishi, davom ettirish va migratsiya, uchrashuv statistikasi, mavjud ovoz va tanaffus taqdimoti regressiyalari.
- **O‘tdi:** barcha Java manbalari, gesture/lifecycle va mavjud menyu testlari; to‘rtta ekran nisbatida tezkor uchrashuv hamda liga/kubok/CL uchun barcha besh qiyinlik tanlovi va bosish nishonlari. Uchta joriy menyu ko‘rinishi ko‘z bilan ham tekshirildi.
- **O‘tdi:** `verify_mobile.ps1 -Abi arm64-v8a` va `verify_mobile.ps1 -Abi armeabi-v7a`. Ikkala arxitektura noldan yig‘ildi; mavjud eski koddagi ogohlantirishlar bor, yakuniy yig‘ilishlarda xato yo‘q.
- **O‘tdi:** tekshiruvlardan keyin `build_verified_apk.ps1` bilan APK yig‘ildi. `verify_apk.ps1` imzo, ZIP tekislanishi, 2026.20.1 / 24 versiyasi, haqiqiy ilova ID si, ARM64 va ARM32 kutubxonalari, joriy native kutubxonalar bilan hash tengligi, sozlamalar va resurslarni tasdiqladi.

**APK SHA-256:** `bf09288d3ce7c583ccd84ea44391d47947cbf44ae93041e36eff6be00549100a`

To‘liq jurnallar va ikki menyu ko‘rinishi manba arxivining `evidence/repair_2026_20_1/` papkasida saqlangan.

## Amaliy tekshiruv chegarasi

Ish davomida ADB orqali ulangan telefon topilmadi. Shuning uchun telefondagi real FPS, futbolchining his qilinadigan burilish tezligi, qurilmaga o‘rnatish va to‘liq uchrashuv sinovi tasdiqlangan deb ko‘rsatilmaydi. Kod, deterministik sinovlar, native kompilyatsiya va APK tekshiruvlari alohida qayd etiladi.
