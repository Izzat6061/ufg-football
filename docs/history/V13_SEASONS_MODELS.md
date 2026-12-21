# UFG 2026.13.0 — version code 16

## Menyu va turnirlar

«Состав» ichidan «Играть» olib tashlandi. Asosiy menyudagi «Матч» chempionatlar tanlovini ochadi: «Лига чемпионов», tanlangan milliy liga va «Кубок». Milliy liga/kubok ichida haqiqiy liga va klub tanlanadi. «Начать матч» faqat tanlangan turnirning «Обзор» bo'limida bor. Asosiy menyuda shu ligaga takroriy yorliq yo'q.

Turnirlar alohida **user/competitions.sqlite** bazasida: ishtirokchilar, qura/seed, taqvim, boshlangan fixture, hisob, penalti natijasi, statistika, texnik mag'lubiyat va mavsum yakunlari saqlanadi. Yangi tur natijalari bitta SQL tranzaksiyada yoziladi. Natija saqlanmasa chiqish tugmasi ochilmaydi; saqlash qayta urinadi. Bir fixture ikkinchi marta hisobga olinmaydi. Ilovani qayta ochish qurani yangilamaydi. Joriy mavsum tugagachgina «Следующий сезон» ochiladi; oldingi natijalar o'chirilmaydi. «История»da mavsum raqami, o'rin, ochko, gollar va yakun saqlanadi.

Mahalliy o'yin formatlari:

- Liga: mavjud klub ishtirokchilari bilan uy/mehmon davrasi, 3/1/0 ochko, tenglikda gollar farqi va urilgan gollar.
- Liga chempionlari: mavjud tarkibdan 36 tagacha klub, takroriy raqibsiz 8 tagacha ligaviy tur, keyin pley-off. 24+ qatnashchida dastlabki 8 klub to'g'ridan-to'g'ri o'tadi, 9–24-o'rinlar saralash o'ynaydi. Kamroq qatnashchiga mos qavs ishlaydi.
- Kubok: to'liq qavs uchun 2 darajali ishtirokchilar soni, foydalanuvchi klubi har doim kiradi.

Bu UEFA rasmiy reglamentining to'liq nusxasi emas: savatlar/davlat cheklovlari va ikki o'yinli pley-off yo'q. Pley-off o'yini mavjud engine bilan qo'shimcha vaqtgacha o'tishi mumkin; tenglik qolsa **penalti seriyasi avtomatik hisoblanadi**, interaktiv penalti rejimi emas. Alohida penalti hisobi taqvim va yakuniy tabloda ko'rsatiladi; u oddiy gol hisobini sun'iy oshirmaydi. Foydalanuvchisiz uchrashuvlar hisoblanadi. Ilova match o'rtasida yopilsa o'sha tugamagan fixture qaytadan boshlanadi; daqiqadan davom ettirish bu versiyada yo'q.

Oldingi karyera/liga saqlovlari o'chirilmagan. Yangi chempionat bazasi ularni avtomatik ko'chirmaydi. Transfer/karyera boshqaruvi mavjud tizimida qoladi.

## Tanaffus va yakun

Haqiqiy MatchData orqali birinchi taym statistikasi Canvas tabloda chiqadi. 3D stadion o'chirilmaydi; fon kamerasi maydon bo'ylab sekin yuradi. «Продолжить» hisob/emblemalar, markazda «Состав», yonlarda «Тех. поражение» va «Статистика» bo'lgan ekran ochadi. Statistika yana maydon fonidagi tabloni ko'rsatadi. Tasdiqlash ham Canvas ichida; tasdiqsiz texnik mag'lubiyat yozilmaydi. Texnik natija odatda 0:3; raqib allaqachon kamida 3 gol farq bilan yutayotgan bo'lsa, mavjud hisob saqlanadi.

Ikkinchi davom etish ekranni yumshoq qoraytiradi. To'liq qora qismda mavjud taym davom etish/kickoff jarayoni ishga tushadi, shu paytda futbolchilar tayyor joylashuvga o'tadi; ekran ochiladi va hakamning mavjud hushtagi bilan o'yin boshlanadi. O'tish paytida takroriy bosish bloklangan. Mehmon tomon boshqarilsa ham o'z jamoasining tarkib/taktikasi ochiladi. Match yakunida ham maydon fonidagi tablo bor; natija SQLga yozilgandan keyin menyuga silliq qaytiladi.

Match soati birinchi haqiqiy kickoffdan keyin maydondagi to'xtashlarda ham yuradi. Yo'qotilgan vaqt hisoblanadi, 45/90 va qo'shimcha taymlarda +N belgisi chiqadi. E'lon qilingan qo'shimcha daqiqalar o'zgarmaydi, ulardagi keyingi to'xtashlar ham yakun muddatini uzaytiradi. Pauza va replay ko'rish vaqti qo'shilmaydi. Liga o'yinidagi durang endi avtomatik qo'shimcha taymga o'tmaydi.

## Yuborilgan oltita GLB

Curtua.glb → Courtois; carvajal.glb → Carvajal; mbappe.glb → Mbappé; Rudiger.glb → Rüdiger; tchuameni.glb → Tchouaméni; valverde.glb → Valverde. Ikki eski shaxsiy model almashtirildi, to'rtta yangi shaxsiy model qo'shildi: jami 17 native donor model. O'zgarish mavjud SQL player ID, mulkchilik yoki transfer tarixini almashtirmaydi.

Oltita faylda animatsiya kliplari yo'q; yangi meshlar mavjud native skelet/kliplarga moslangan. Asl poligonlar soni saqlangan, yuz/teri/soch/butsa base-color rasmlari asl GLBdan baytma-bayt olingan. Klub formasi avvalgi moslash tizimidan foydalanadi. Bu native shaderga moslashtirish, GLBning butun PBR renderini aynan takrorlash emas. Animation Controller, mavjud skelet, kliplar, davomiylik, Root Motion, zarba/pas/to'p fizikasi o'zgarmagan. Avvalgi 428 yozuvli himoya etaloni yangilanmagan; faqat so'ralgan 6 model fayllari va 4 nom bog'lanishi alohida hash ruxsati bilan tekshiriladi.

## Sifatni pasaytirmasdan optimizatsiya

- Jonli o'yin paytidagi 5 soniyalik umumiy resurs tozalash menyu/tanaffusga surildi. Bu o'zgarmagan modellar/teksturalar sifatini kamaytirmaydi.
- Barcha 10 boshqaruv yozuvi yuklanish/intro vaqtida bitta to'liq o'lchamli shrift atlasida tayyorlanadi. Birinchi marta «Прессинг», «Навес» kabi amalni bosganda shrift rasterizatsiyasi/tekstura yaratilmaydi.
- Boshqaruv chizishi 5 o'rniga 2 GPU draw, har kadrda 5 o'rniga 1 buffer ajratish va bitta umumiy upload ishlatadi. GL holati qayta tiklanadi; geometriya/shrift o'lchami bir xil.
- Render aniqligi, grafika darajasi, poligonlar va mavjud stadion/shader sifati pasaytirilmagan. Chim rangi va oldingi zarba/pas algoritmlari o'zgarmagan.

## Tekshiruv va cheklov

SQL qayta ochish, saqlangan qura, pending fixture, bloklangan yozuvda rollback/qayta urinish, takroriy natija himoyasi, liga/CL/kubok tugashi, yangi mavsum va tarix; haqiqiy clock algoritmi; UI yo'llari/4 ekran nisbati, Canvas tasdiqlash va fade input himoyasi; 17 model, 6 asl GLBning poligon/tekstura hash/egasi; eski animatsiya/fizika etaloni va ishlab chiqarish shaderlari tekshirilgan. Asl native zarba/pas kliplarining ikkita pozasi yangi oltita model bilan alohida render qilingan. ARM64 va ARM32 yig'iladi; APK imzo, versiya, aktivlar va moslash tekshiruvlaridan o'tadi.

**Telefon ulanmagan.** Telefonda to'liq match, fon kamera/fade/hushtakning birgalikdagi ishlashi, FPS, xotira, qizish va real qotishlar hali tekshirilmagan. Qotish butunlay bartaraf bo'ldi deb da'vo qilinmaydi. PNGlar koddan yaratilgan UI/model prevyusi; telefon skrinshoti emas. Haqiqiy frame/memory o'lchash uchun project/profile_phone.ps1 bor.

Tekshiruvlar: project/verify_mobile.ps1; project/tests/verify_v13.ps1 -Zig <zig.exe>; verify_donor.ps1; verify_mobile_vectors.ps1; verify_shaders.ps1; verify_v12.ps1; verify_apk.ps1. Yig'ish: project/build_verified_apk.ps1. Dalillar: evidence/v13.
