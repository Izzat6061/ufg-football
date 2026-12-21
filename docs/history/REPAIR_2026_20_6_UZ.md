# UFG Football 2026 — 2026.20.6 / 29

Bu versiya kamerani pasaytiradi va gol sahnasini foydalanuvchining oxirgi ko‘rsatmasiga mos ravishda faqat gol urgan futbolchining burchak tomon yugurib, yolg‘iz Siuuu qilishiga almashtiradi. APK barcha yakuniy kod tekshiruvlaridan keyin yig‘ildi.

## Qaysi talab bajarildi

Asos: “Codex Camera And Celebration Prompt.md” (SHA-256: e697ae1795cd34bb8dabfb938e73eefc6552f1f6ab3fdec7f332a2b761605649). Hujjatdagi 13,8 m kamera va ko‘p ishtirokchili kadrlar foydalanuvchining keyingi aniq talablari bilan almashtirildi: kengroq, pastroq qiya kamera; quchoqlashsiz, raqiblar va jamoadoshlarsiz, faqat gol muallifi qatnashadigan Siuuu taqdimoti.

## O‘yin kamerasi

Standart balandlik **17 m**, masofa **34 m**, FOV **25,5°**, yon burilish **3°**. Balandlik sozlamasi 15,5…19 m; baland to‘p uchun qo‘shimcha 1,5 m bilan eng ko‘pi 20,5 m. Masofa 32…38 m, FOV 24…27°. Bu 28 m ko‘rinishdan pastroq bo‘lib, maydonni kengroq saqlaydi.

Kuzatuv prujinalari, tezlikka bog‘liq yumshatish, cheklangan oldinga qarash va ravon stadion chegarasi qo‘llanadi. Ko‘rish doirasini saqlash tuzatishi kameraning tayyor holatini keskin ko‘chirmaydi, uning maqsad nuqtasini cheklaydi.

Sinov: 3672 statik va 13500 harakat holati haqiqiy dvijok proyeksiyasi bilan o‘tdi. 10 ms dagi eng katta qadam 0,3528 m; tezlanish 536,98 m/s², tez almashuvchi kuzatuv holatida qadam 0,12064 m. 27 joylashuvda landshaft telefonlarda kamida 6 ta yaqin sinov futbolchisi ko‘rindi (4:3 da 4); ko‘rinadigan kenglik kamida 20,07 m. Standart pastga qarash eng ko‘pi 39,45°, futbolchi bo‘yi ekran balandligining 9,6…12,1 foizi. Bu sinov joylashuvi, jonli o‘yindagi futbolchilar soni kafolati emas. Stadiondagi 900 ko‘rish chizig‘i tom va tribunaga urilmadi.

## Bitta uzluksiz Siuuu sahnasi

- 0…600 ms: golning jonli ko‘rinishi.
- 600…2800 ms: gol urgan futbolchi burchak tomon 3,6 m yengil yuguradi; eng katta sahna tezligi 2,46 m/s dan past. Burchak yaqinidagi boshlanish joyi faqat namoyish uchun sahnalashtiriladi; haqiqiy futbolchi holati va to‘p fizikasi o‘zgartirilmaydi. Qo‘nish joyi ikkala chiziqdan 5,5 m ichkarida, stadion to‘siqlaridan oldinda.
- 2800…3030 ms: oyoq tirash va tizzani bukib sakrashga tayyorlanish.
- 3030…3710 ms: 0,68 m sakrash va 180° aylanish.
- 3710…7600 ms: qo‘llarni pastga-orqaga ochish, ko‘krakni kerish, keng oyoq bilan amortizatsiyali qo‘nish va sokin nafas harakati.

Kamera yugurishda old-yon tomondan ko‘rsatadi; 2,6 soniyali ravon aylanish va sekin yaqinlashish bilan qo‘nishni kuzatadi. Nishonlash ichida boshqa kadrga keskin o‘tish yo‘q. Sakrash balandligining faqat 18 foizi kamera nishoniga qo‘shiladi, shuning uchun futbolchining ko‘tarilishi ko‘rinadi. Bosh va oyoqlar tekshirilgan ekran nisbatlarida sig‘adi.

Quchoqlash, raqiblar tortishuvi va darvozabon reaksiyasi olib tashlandi. Gol sahnasida 21 boshqa futbolchi va uch hakam mavjud render yashirish usuli bilan chiqariladi. Bu original takror kadri yozilgandan keyin bajariladi. Oddiy render va original takror orqali tana hamda soch ko‘rinishi avtomatik tiklanadi. Har bir 22 ta ehtimoliy gol muallifi uchun bu yo‘l alohida tekshirildi.

Mavjud native yurish/yugurish kliplari tanlanadi; qadam fazasi yurilgan masofaga bog‘langan. Avvalgi 1,45 tezlik kategoriyasi o‘rniga dvijokdagi amaldagi 0 / 3,5 / 5 kategoriyalari ishlatiladi. Qo‘nishda son, tizza va to‘piq holati oyoqning yerga tiralishiga yechiladi. 3 xil bo‘y va ikkala hujum yo‘nalishida 4200 haqiqiy render namunasi, 4944 oyoq nishoni tekshirildi: eng katta to‘piq xatosi 0,01112 m, turgan oyoqning gorizontal siljishi sinov aniqligida nol.

## Takror va gol hisobi

Sahna 7600 ms davom etadi, yakuniy parda 7220…7600 ms. Hakamning avvalgi 6000 ms qayta boshlash vaqti gol sahnasini erta uzib qo‘yishi tuzatildi. Takrordan qaytishda boshlanish original hakam oqimiga topshiriladi. Tabiiy tugash hamda 600 / 1000 / 6000 / 7200 ms da o‘tkazib yuborish sinovlarida takror qayta-qayta ochilmadi. Match va replay vaqtlarini sun’iy o‘zgartirish kiritilmadi; gol muallifi, avtogol va shaxsiy gol soni saqlandi.

## Yakuniy tekshiruvlar

- Gol rejissurasi: 8400 vaqt/holat namunasi, 15120 haqiqiy matritsali to‘liq tana proyeksiyasi; uzluksiz kamera va faqat bitta futbolchi.
- Gol kamerasi: stadionning haqiqiy geometriyasida 486 kamera va 1458 oyoq/tana/bosh ko‘rish chizig‘i to‘siqsiz; ikkala hujum tomoni, chekka joylashuvlar va uchta ekran nisbati.
- Mavjud 33047 uchburchakli Ronaldo modeli, 13 suyakli skelet, native klip interpolatsiyasi va production shader bilan 12 ta ko‘rik kadri olindi. Turgan oyoq kiyimining tagi sinov yer sathidan taxminan 7 mm yuqorida; bu yer sathi −0,03 m bo‘lgan sxematik ko‘rik. Kadrlarda boshqa futbolchi yo‘q.
- Original render: 1200 takroriy kadr animatsiya yoki tarix yozuvini qayta hisoblamadi; yangi holatlar va vaqt orqaga qaytishi o‘tdi.
- Java va boshqaruv: barcha manbalar yig‘ildi; to‘rtta ekran nisbatida gol kartasi, xavfsiz skip, beshta qiyinlik darajasi va oldingi touch/recovery/lifecycle tekshiruvlari o‘tdi.
- Oldingi dribling, pressing, zarba mo‘ljali, himoyachi tanlash, kontakt tiklanishi, liga saqlanishi, audio va tanaffus tekshiruvlari o‘tdi. Asosiy o‘yin boshqaruvchilari, to‘p fizikasi, kliplar va shaderlar bu versiyada baytma-bayt saqlandi.
- ARM64 va ARM32 joriy koddan yig‘ildi. APK imzosi, alignment, 2026.20.6 / 29, ilova identifikatori, ikkala native kutubxona va joriy resurslar hash bilan tekshirildi.

## Chegaralar

Bu mavjud skeletga yozilgan animatsiya rejissurasi; haqiqiy harakatni yozib olingan mocap klipi qo‘shilmadi. Ko‘rik rasmlari sinov sahnasi, telefondan olingan gameplay yoki video emas. Telefon ulanmagani sababli qurilmadagi FPS, jonli sahna taassuroti va barcha o‘yin holatlaridagi ko‘rinish tasdiqlanmadi. Mavjud yuz/barmoq suyaklari va ovoz resurslari saqlandi.

## Manba va saqlanish

V20.5 dagi 1477 asosiy fayldan 1468 tasi aynan saqlandi, 9 tasi kamera/gol ko‘rsatish va vaqt uzatish uchun o‘zgardi, asosiy resurs qo‘shilmadi. Avvalgi nusxalar history/pre_balance_20_6 ichida. Dastlabki 460 yozuvli himoya bazasi o‘zgartirilmadi; yagona ko‘rib chiqilgan render o‘zgarishi alohida qo‘shimcha hash ro‘yxatida tekshiriladi. Batafsil farqlar: V20_6_CHANGED_FILES.json. Jurnallar va ko‘riklar: evidence/repair_2026_20_6.

Eski APK va ZIP fayllar saqlandi. Foydalanuvchining oxirgi ko‘rsatmasiga binoan yangi manba bitta to‘liq ZIP shaklida beriladi.

APK SHA-256: 326338e87116361b25f06a60fa7bc9c31721dc928071b15a146faedbb5ff620e
V20.5 asos ZIP SHA-256: 5b60d8e01cf95f5a986f9f516cf045dfa2261297b5ad9d63b7ac68442b6c4046
Dastlabki 460 yozuvli baza SHA-256: b5bbd3caf83b0661411899f95b7bcbee6e9b9b00318e0ebbe05eb1b1c4e0d4c2
