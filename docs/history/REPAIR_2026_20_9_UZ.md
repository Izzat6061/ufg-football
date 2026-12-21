# UFG Fotball 2026 — 20.9

Sana: 2026-10-18. Asos: foydalanuvchi bergan 20.8 manba arxivi va `model.glb`.

## Tuzatishlar

- **Sprint va to‘p nazorati.** O‘zining yaqindagi yerlatib dribling tegishidan so‘ng egalik belgisi qisqa uzilganda yaqin nazorat darhol kuchli qabul qilish tegishiga almashmaydi. Himoya chegarasi 450 ms / 2.05 m; raqib tegishi, uzoq to‘p, pas, zarba, havodagi to‘p, standart vaziyat va super-cancel bu yo‘lga kirmaydi. To‘pga tortish kuchi yoki pozitsiyani majburan o‘zgartirish qo‘shilmadi. Oddiy ushlab turilgan sprint knock-on yoqmaydi; mavjud ataylab uch marta bosish usuli saqlandi.
- **Chap-o‘ng qanotlar.** Sostavning oldindan ko‘rish va jonli tarkib ekranlaridagi ko‘ndalang koordinata bir xil to‘g‘rilandi. Maydondagi jamoa sxemasi o‘zgartirilmadi.
- **Ravonlik.** Kamera ko‘rish chegarasi ekran nisbatidan hisoblanadi. Ekrandan tashqaridagi ortiqcha chizish kamayadi; ekran aniqligi, teksturalar va grafika darajalari saqlanadi.
- **Muxlislar.** 1 428 uzun paneldagi odamlar 29 966 ta alohida tasvirga ajratildi. Ular o‘z joyida kamera tomon buriladi. Atlasning qo‘shni odam/animatsiya kadrlarini aralashtirib yuborayotgan filtr hosilalari tuzatildi. Darvoza ortidagi yaqin povtorda muxlislarni kesayotgan 20 metrlik near plane 0.5 metrga tushirildi. Darvoza setkasi saqlandi.
- **O‘yin kamerasi.** Standart balandlik 15.6 m, masofa 31 m, vertikal ko‘rish burchagi 23.5°. Maydon chetida zarur bo‘lsa ko‘rish burchagi 26° gacha silliq kengayadi. Eski saqlangan kamera bir marta yangi sozlamaga ko‘chiriladi; keyingi qo‘lda sozlash saqlanadi.
- **Yangi gol nishonlash.** `model.glb` ichidagi `Brag_n_Claps_Clean` harakati ajratildi: 53 ta kanal, 300 ta kadr, 9.967 soniya. Faqat animatsiya va uni moslash uchun skelet ma’lumoti olindi. Personaj, mesh va teksturalar ko‘chirilmadi. Harakat mavjud futbolchining 13 suyakli skeletiga moslandi; faqat gol urgan o‘yinchi bajaradi. Oldingi SIUU harakat yo‘li olib tashlandi. Animatsiya to‘liq tugagach 100 ms ushlash va 380 ms yopilish o‘tishidan so‘ng mavjud povtor ishga tushadi. O‘tish animatsiyaning o‘z vaqtiga bog‘langan. Qo‘lda o‘tkazib yuborish tugmasi saqlandi.
- **Menyular.** Faol bo‘lmagan translyatsiya taymeri endi har 100 ms katta menyu ma’lumotini o‘zgartirmaydi. Xona faol bo‘lmaganda menyu JSONi ortiqcha tahlil qilinmaydi. Katta ma’lumotni tahlil qilish alohida oqimga chiqarildi; navbatda bir dona ish yuradi va eski hayot sikli javoblari qo‘llanmaydi. Android menyusi to‘liq yopib turgan eski 3D ko‘rinish chizilmaydi. O‘yin, pauza, povtor va grafik resurslarni yaratish/o‘chirish davom etadi.

## Tekshiruv

- Kirish ZIPidagi 157 ta himoyalangan fizika, boshqaruv va mavjud futbolchi fayli SHA-256 bo‘yicha o‘zgarmagan.
- Sprintdagi qisqa egalik uzilishi kontakt namunasi: oldin 7.4323 m/s, keyin 6.3132 m/s. Bu laboratoriya holati, telefondagi tezlik o‘lchovi emas.
- 2 424 boshqaruv holati, 256 kontakt taqqoslash, pas/zarba va mavjud kuchlar bilan to‘p trayektoriyasi tekshirildi.
- Kamera: 3 672 statik va 15 660 harakatli proyeksiya; 900 stadion orqali ko‘rish nuri. 27 tarkib namunasida kamida 6 yaqin futbolchi; yaqin futbolchi bo‘yi ekran balandligining 11.4–14.1 foizi. Jonli o‘yindagi futbolchilar soni vaziyatga bog‘liq.
- Animatsiya: 997 render namunasi; uch ekran nisbati; to‘liq klip tugashidan oldin avtomatik povtor boshlanmaydi. Mavjud 33 047 uchburchakli o‘yinchi modelidagi to‘qqiz kadrda oyoq tagi 0.025–0.076 m oralig‘ida, yerga botish aniqlanmadi.
- Muxlis geometriyasi haqiqiy ASELoader orqali yuklandi: stadionda 66 144 uchburchak; qiymatlar chekli, materiallar mavjud. Haqiqiy shader bilan old, qiya va yaqin darvoza orti kadrlarida ko‘rinish tekshirildi.
- Android Java manbalari yig‘ildi. Shader variantlari bog‘landi; maydon va o‘yinchi material tekshiruvlari o‘tdi. 1 000 faol bo‘lmagan xona/menyu so‘rovida JSON obyektlari yaratilmaydi; mavjud mahalliy ulanish va tezkor bosish sinovlari o‘tdi.

Android ARM64 va ARMv7 kutubxonalari o‘zgarmagan, holati tekshirilgan oldingi kompilyatsiya natijalaridan foydalanib qayta bog‘landi; o‘zgargan birliklar va yangi vaqt chegarasiga bog‘liq referee birligi qayta kompilyatsiya qilindi. Yig‘ish dalillari `evidence/v20_9/` ichida. Loyihani odatdagi Gradle/CMake yo‘li bilan toza yig‘ish ham mumkin.

**Chegara:** jismoniy Android telefon ulanmagan. Telefonda FPS, frame-time, uzoq o‘yin, qizish va batareya ko‘rsatkichlari o‘lchanmagan. Bu to‘plamdagi rasmlar haqiqiy o‘yinchi/tekstura/shaderlardan olingan sinov tasvirlari; telefon o‘yinidan yozib olingan video emas. 60 FPS kafolati berilmaydi.

## Fayllar va qayta tekshirish

Yangi harakat: `project/app/src/main/assets/media/animations/celebration/brag_claps.animation.json`. Uni foydalanuvchining GLB faylidan qayta ajratish vositasi: `project/tools/import_goal_motion.py` (numpy kerak); modelni loyihaga ko‘chirmaydi.

Joriy tekshiruv: `project/tests/verify_v20_9.ps1 -Zig <zig.exe>`. Oldingi versiyalarning scope sinovlari tarixiy chegaralarni tekshiradi; 20.9 uchun yangi kirish nuqtasidan foydalaning.

Oddiy yig‘ish: `project/gradlew.bat -p project assembleDebug` (JDK 17, Android SDK 34, NDK 23.1.7779620, CMake 3.22.1).

![Yangi harakat mavjud futbolchida](previews/v20_9/celebration.png)

![Muxlislar oldin va keyin](previews/v20_9/crowd.png)
