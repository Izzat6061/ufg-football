# v9.2 — tabiiyroq mobil gazon

VersionCode 11, versionName 2026.9.2. v9.1 match yuklash tuzatishi saqlangan.

## Faqat gazon tasviri

- Foydalanuvchi bergan rasmga yaqin to‘q yashil/olive asosiy turf materiali.
  Bu ekran ustiga qo‘yiladigan rang filtri emas.
- Eski seamlessgrass08 teksturasining yorqinlik detallari saqlanadi.
  Mayin patchlar neytral yorqinlikda, qo‘shimcha rangli donalarsiz yaratiladi.
- 5,5 metrli o‘rim yo‘llari yumshoq chegaraga ega; kuchli shaxmat naqshi kamaytirildi.
- Quruq tabiiy o‘t uchun specular kamaytirildi. Faqat pitch_01–pitch_04
  materiallari yaqin masofadagi ko‘k tumandan ozod qilindi.
- Yashil pikselga qarab rang o‘zgartiruvchi umumiy chroma mask olib tashlandi.
  Oq chiziq overlay’i o‘zgartirilmagan.
- Kamera, UI, futbolchilar modeli, boshqaruv, AI, to‘p fizikasi va qoidalar o‘zgarmadi.

Qo‘shimcha tekstura, geometriya, sampler yoki chizish bosqichi yo‘q. Asosiy
tekstura eski hajmda match yuklanayotganda yaratiladi; har kadrda CPU gazon
hisobi qo‘shilmagan. Telefonda FPS o‘lchanmagan, unumdorlik kafolati berilmaydi.

## Tekshiruvlar

- UFGPitchAppearanceTest: faqat to‘rtta pitch materialini tanish, tabiiy
  reflectance chegaralari, uzluksiz o‘rim chegaralari, rangsiz detail modulyatsiyasi.
- verify_shaders: 28 kombinatsiya, haqiqiy mobile shader’da pitchsurface tarmog‘i.
  RGB 27/55/7 namunasi 27/54/7 chiqdi; oq chiziq namunasi 208/208/208 bo‘lib qoldi.
- Native gazon ko‘rinishi mavjud grass detail fayli bilan alohida ko‘rib chiqildi.
  Bu butun o‘yinning telefon skrinshoti emas.

## Yuz teksturasi haqidagi savol

skin.jpg va skin01–skin04.png fayllari 16×16 bir xil teri rangli teksturalar.
Ko‘z, qosh, lab yoki individual yuz tasviri mavjud emas. Skin01–04 hash’lari
foydalanuvchi bergan dastlabki v7 ZIP bilan aynan bir xil ekanligi tekshirildi.
HumanoidBase yuzga alohida face atlas emas, GetSkinColor orqali shu skin
fayllaridan birini ulaydi. Bu versiyada yuz assetlari o‘zgartirilmagan.
Tuzatish uchun model UV’siga mos batafsil yuz/teri atlasi kerak.
