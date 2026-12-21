# v9 — mobil boshqaruv va muxlislarni tuzatish

Bu fayl v7/v8 hujjatlaridagi eski kamera, indikator va muxlislar tavsifidan ustun turadi. Oldingi telefon FPS natijalari v9 natijasi emas.

## Tuzatilgan muammolar

- Gigant: oldingi foreground uchun ishlatilgan futbolchi modeli butunlay donor Lewis modeli bilan almashtirildi. Model metr o‘lchovida eksport qilindi, oyoqlari tribunaning haqiqiy qator balandligiga qo‘yildi.
- Muxlis o‘lchami: eski 1,002 m baland panellar 1,85 m qilindi, 4 m tekstura takroriga 10 o‘rniga 6 inson joylashtirildi. Har kadrda bir inson boshqa personajga aylanib qolishi va tasvir o‘rtasidan boshqa animatsiya chizilishi tuzatildi.
- Haqiqiy 3D: donorning 50 264 uchburchakli modeli animatsiya pozalari va UV chegaralarini hisobga olgan holda 34 077 uchburchakka tushirildi. 64 poza 1024×2048 pozitsiya teksturasida; interpolatsiya GPU’da. Grafik sifatiga qarab 8/12/16 foreground muxlis, bitta umumiy model va material. Orqa tribuna guruhlab chiziladi. Alohida CPU skelet animatsiyasi yo‘q.
- Ism va indikator: ism hamda yashil nuqta futbolchi geometriyasi bilan bir xil kamera kadrida native rendererda chiqadi. Android’dagi kechikuvchi alohida belgi va sakrovchi PC kursori chizilmaydi.
- Dribling: joystick markazi 4%, kichik harakat sekin yaqin nazorat beradi. Kichikroq radius, kengroq analog oraliq, native qo‘shimcha filtrsiz javob; touch boshqaruvda yo‘nalishni eski yugurish tomonga tortuvchi stickyRunDirection o‘chirildi.
- Pas: mobil rejimda yo‘nalish, taxminiy masofa va bosish vaqtiga mos jamoadosh tanlanadi. Yengil burchak xatosi kechiriladi; kuch va yo‘nalish jamoadoshning to‘p tegadigan paytdagi taxminiy joyiga moslanadi. Nishon zarba animatsiyasi davomida saqlanadi. Kesma pasning oldinga bo‘sh joyga chiqish xususiyati saqlanadi.
- Zarba: barmoqning bosish davomiyligi native’ga tayyor quvvat sifatida bir marta yuboriladi. Qo‘yib yuborgach ikkinchi marta quvvat yig‘ish yo‘q. Qisqa zarba quvvati kamida 0,48; 650 ms bosishda 0,98 gacha oshadi. Asl to‘p fizikasi va futbolchi atributlari qo‘llanadi.
- Kamera: yangi standart masofa 30,16 m, balandlik 14,56 m, FOV 28,3°. Avvalgi PC telefoto formulasi mobil framing uchun ishlatilmaydi. Eski saqlangan kamera sozlamalari v9 ga bir marta moslanadi.
- Taqdimotdagi “O‘TKAZISH” matni kesilmaydigan qilib joylashtirildi.

## Tekshiruv

Java gesture va ekran testlari, haqiqiy native touch/bridge testi, pas nishoni/zarba chegaralari testi o‘tdi. ES/WebGL2 shader kombinatsiyalari va donor modeli bilan haqiqiy VAT render tekshirildi; modelning old/orqa poligonlari ham tekshirildi. Android APK ARM64 va ARM32 uchun yig‘ildi, imzo, alignment va yangi crowd asset hash’lari tekshirildi.

Bu sessiyada ADB ro‘yxatida telefon yo‘q edi. Shuning uchun v9’ning telefondagi haqiqiy FPS, uzoq qizish va qo‘lda boshqarish hissi hali qurilmada o‘lchanmagan. Renderer tekshiruvi butun o‘yinning telefondagi sinovi sifatida ko‘rsatilmaydi.

Donor importini takrorlash: Windows PowerShell 5.1 orqali `project/tools/import_donor_crowd.ps1 -DonorRoot <donor papkasi>`. Tayyor konvertatsiya qilingan assetlar ZIP ichida bor, oddiy build uchun donorni qayta import qilish kerak emas.
