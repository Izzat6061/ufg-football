# UFG 2026.12.0 — Android, version code 15

## Interfeys

- Asosiy menyuda faqat «Играть», «Карьера», «Лига», «Состав», «Трансферы», «Настройки». Izohlar, takroriy o'yin tugmasi va markazdagi klub tanlash bloki olib tashlandi. Klub tanlash o'yinni sozlash ichida qoladi.
- Ronaldo rasmi faqat dastlabki kirishda. Menyuda Ronaldo rasmi yo'q.
- Donorning UFG → qorayish → Ronaldo → yuklanish → menyu ketma-ketligi native loyihaga moslandi. Asl donor fonlari va elektr ovozi baytma-bayt saqlangan. Unity C# kodi ushbu C++/Java o'yinida bevosita bajarilmaydi; uning holatlar ketma-ketligi va o'tishlari moslashtirildi.
- Ruscha interfeys: 775 tarjima kaliti va Cyrillic harflari bor Ubuntu shrift. Shrift o'zgartirilmagan; Canonical mualliflik ma'lumoti shriftning o'zida va UFL litsenziyasi assets/media/fonts/ubuntu ichida. Litsenziya manbasi: https://canonical.com/legal/font-licence
- Joystik va o'yin tugmalari o'yinning GLES canvas qatlamida chiziladi. Android qatlami teginishlarni qabul qiladi, tugmalarni chizmaydi. Bir vaqtning o'zida joystik va amal tugmasi ishlashi saqlangan.
- Oddiy «Пас» — uzatma, pas ustida yuqoriga surish — zonaga qarab «Навес» yoki «Вынос». «Удар» ikkala yarim maydonda ham zarba bo'lib qoladi. Himoyada «Смена», «Подкат», «Опека», «Прессинг».

## Match

- Prezentatsiyadagi uy/mehmon muxlislari yozuvlari olib tashlandi.
- Gol → nishonlash → UFG o'tishi → saqlangan haqiqiy epizodning 0.8x takrori → UFG o'tishi → mavjud boshlash jarayoni. Takrorda ikkinchi marta fizika, gol, hisob yoki karyera yozuvi bajarilmaydi. Dastlabki gol va kam kadrli takror oynasi cheklangan; intro kadrlari takrorga kiritilmaydi.
- Nishonlashda faqat futbolchilarning harakat vektorlari moslangan. Donor nomli futbolchilarning pozitsiyalari donor katalogidan. Shaxsiy modeli bo'lmagan maydon futbolchilariga hammaga modeli ulanadi; hakamlar bundan mustasno.
- Animation Controller, skelet, animatsiya kliplari, davomiyligi va Root Motion o'zgartirilmagan. Model ulanishidagi bir qatorli tuzatish bundan alohida tekshirilgan.
- V11 zarba, pas, containment va to'p fizikasi saqlangan.
- Chimning RGB/albedo funksiyasi va 15 manba teksturasi V11 bilan aynan bir xil. Faqat normal mikrodetal, filtrlash va yaltiroqlik moslandi. Yangi rang qo'shilmagan.

## Tekshiruv

Ikkala ARM64/ARM32 native yig'ish, Java kompilyatsiyasi, multitouch/gesture, kirish holatlari, ruscha shrift, ekran o'lchamlari, donor karta/pozitsiya migratsiyasi, shaderlar, zarba/containment matematikasi, takror oynasi va himoyalangan manbalar tekshirildi. APK imzosi, hizalanishi, 15/2026.12.0 versiyasi, ikkala ARM kutubxonasi va paketlangan aktivlarning manbaga mosligi tekshirildi.

Telefon ulanmagan. Qurilmada ishga tushirish, to'liq match, FPS, qizish va boshqaruv hissi hali tekshirilmagan. PNG/MP4 — ishlab turgan UI chizish kodidan olingan kompyuter prevyusi, telefon videosi emas.

Yig'ish: project/build_verified_apk.ps1 (avval verify_mobile.ps1 bilan native tekshiruv kataloglari tayyorlangan bo'lishi kerak). Sinovlar: project/verify_mobile.ps1, project/tests/verify_v12.ps1, verify_donor.ps1, verify_mobile_vectors.ps1, verify_shaders.ps1, verify_apk.ps1. Tekshiruv dalillari evidence/v12 ichida.
