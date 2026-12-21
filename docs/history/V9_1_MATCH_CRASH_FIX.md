# v9.1 — matchga kirishdagi yopilish tuzatishi

Android versionCode: 10. VersionName: 2026.9.1.

## Sabab va tor doiradagi tuzatish

v9 dagi konvertatsiya qilingan `supporter.ase` faylida `SCENE/SCENE_FILENAME`
metama’lumoti yo‘q edi. Eski `ASELoader::Build` ushbu mavjud bo‘lmagan bo‘limga
murojaat qilgan. Eski fayl va eski yuklovchi bilan host testida access violation
qayta chiqarildi (Windows exit code -1073741819).

- Eksportchiga va tayyor modelga yetishmagan bo‘lim qo‘shildi.
- Yuklovchidan ishlatilmaydigan SCENE metama’lumotiga majburiy murojaat olib tashlandi.
- Donorning kvantlangan tinch pozasida ayrim qirralar bir nuqtaga tushadi.
  VAT shaderida ishlatilmaydigan bind-pose tangentlari endi faqat shu model uchun
  xavfsiz doimiy qiymat oladi. Noto‘g‘ri NaN grafik atributlar GPU’ga yuborilmaydi.
- Kamera, pas, zarba, joystick, AI va to‘p fizikasi v9 holatida saqlandi.

## Sinov chegaralari

`project/tests/verify_crowd_load.ps1` haqiqiy native ASE parser va mesh
yuklovchisini ishlatadi. Faqat SDL fayl ochishning o‘rniga yuklovchining mavjud
ifstream fallback’i, rasmni dekodlash o‘rniga fayl mavjudligi tekshiruvi ishlaydi.

Tekshiriladi: 34 077 uchburchakli donor modeli, 9 104 uchburchakli mobil stadion,
modelning metr o‘lchovi, VAT indekslari, material fayllari, barcha vertex oqimlari
sonlarining chekli bo‘lishi. Yetishmagan SCENE bo‘limi alohida regressiya testidir.

Bu kompyuterdagi native yuklash testi, Android’da to‘liq match sinovi emas.
Telefon ADB orqali ulanmagan: qurilmadagi match ochilishi va FPS hali tasdiqlanmagan.
Oldingi versiyalarning telefon natijalari ushbu versiya natijasi deb olinmaydi.

## Yakuniy paket tekshiruvi

ARM64 va ARM32 native kod qayta yig‘ildi. APK imzosi, alignment, versionCode 10,
2026.9.1 nomi va paket ichidagi model/shader fayllarining manbaga mos hash’lari
tekshiruvdan o‘tdi. Testlar SCENE bo‘limi bor va yo‘q holatda ham donor modelini
yukladi; barcha tekshirilgan grafik atributlar chekli sonlardan iborat.

APK SHA256: `661cf53233952f349d178f37a0efb4899f5c76d09a94cc0fd88a7b2b5db870b1`.
