# v9.3 — joystick, pressing, pas va taqdimot

VersionCode 12, versionName 2026.9.3. v9.1 yuklash tuzatishi va v9.2 tabiiy gazon saqlangan.

- Pas va kesma pas barmoq tegishidayoq bir marta yuboriladi; qo‘yib yuborish
  ikkinchi pasni chiqarmaydi. Shu ikki tugmada hold/swipe orqali loft tanlash
  olib tashlandi. Zarba quvvati va chip/finesse usullari saqlandi.
- Android pointer-down/up hodisasidagi barcha barmoqlarning eng yangi
  koordinatasi tugmadan oldin olinadi. Joystick va tugma alohida pointer egasiga ega.
- Joystick radiusi 0.120 ekran birligi; asos normal barmoq safarida siljimaydi,
  faqat juda katta safarda ergashadi. Tugma touch maydoni 1.32 radiusgacha.
- Mobil pas jamoadoshi yo‘nalish/masofa va raqibning taxminiy yo‘lakdagi joyi
  bilan tanlanadi. Kesma pasning oldingi masofa*20% o‘zgarmas uzatishi mobil
  boshqaruvda yugurish, qisqaroq lead va xavfsizroq yo‘lak bilan almashtirildi.
  Shu qabul qiluvchi to‘pga tegish paytida ham saqlanadi. Raqib pasni baribir
  futbol qoidalari bo‘yicha uzib olishi mumkin; to‘p fizikasi o‘zgartirilmadi.
- Mobil pressing bosilganda raqib to‘p egasiga eng yaqin faol maydon o‘yinchisi
  tanlanadi. Ushlab turilganda faqat ancha yaqinroq himoyachi bo‘lsa almashadi;
  belgi ikki teng yaqin o‘yinchi orasida titramaydi. PC tanlash mantiqi o‘zgarmadi.
- Kamera masofasi avvalgi foydalanuvchi sozlamasiga nisbatan 1.05 marta.
  Standart masofa 30.16 m o‘rniga 31.668 m, balandlik 14.56 m va FOV 28.3° saqlanadi.
- Muxlis atlasining bo‘sh yuqori qismi qirqildi: 2.20 m panelda turgan inson
  taxminan 1.78 m bo‘lib, native donor modelining 1.77 m bo‘yiga mos keldi.
  O‘tirgan inson taxminan 1.35 m, qo‘l ko‘targani 1.90–1.94 m; bu tabiiy poza farqi.
- Old ikki qatordagi haqiqiy 3D muxlis joyi ostidagi billboard olib tashlanadi;
  bir joyda ikkita turli o‘lchamdagi odam ustma-ust chizilmaydi. Muxlis kamerasi
  2.2 m orqaga surildi. Orqa qatorlar atlas, old tanlangan joylar haqiqiy 3D.
- Ikkala jamoaning normal kickoff joylashuvi birinchi taqdimot kadridan oldin
  tayyorlanadi. 18/20 soniyadagi mavjud hakam/start ketma-ketligi saqlanadi.

## Tekshiruv

Java gesture/multitouch testi, native pas-risk/pressing tanlash yordamchi
testlari, haqiqiy ASE mesh yuklash testi, 28 shader kombinatsiyasi, pitch rang
izolyatsiyasi va haqiqiy shader’dagi crowd slot almashtirish testi o‘tdi.
Atlasning 24 kadridagi fizik bo‘ylar tekshirildi. ARM64 va ARM32 qayta yig‘ildi;
APK imzo/alignment/version va asset hash tekshiruvlari o‘tdi.

Telefon ADB’da yo‘q: to‘liq match taqdimoti, qo‘lda boshqarish hissi va FPS
qurilmada tekshirilmagan. Ushbu cheklov kompyuterdagi testlar bilan almashtirilmaydi.
Yuz teksturalari bu versiyada o‘zgartirilmadi; ular asl v7 dagi 16×16 tekis rangli fayllar.

APK SHA256: c1f3c349a957bea4acddf3ee547f297b873084ca6b9f14cac44c708581e9d521
