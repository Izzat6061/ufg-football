# UFG Football 2026 — 2026.20.2 tuzatishlari

Versiya: **2026.20.2**, Android versiya kodi: **25**. Sana: 2026-10-17.

Bu yangilanish 2026.20.1 gameplay tuzatishlari ustiga qurildi. Foydalanuvchi yuborgan ikkinchi hujjatdagi takliflar kod va sinovlar bilan tekshirildi. Hujjatdagi tekshirilmagan tezlik/aniqlik da’volari natija sifatida qabul qilinmadi.

## Suratdagi to‘siq sababi va kamera

Eski kamera yaqin yon chiziqdagi vaziyatda taxminan `[5, -77.44, 17.7]` nuqtaga tushib, yuqori tribuna betonining orqasida qolgan. Yetkazilgan stadionning haqiqiy `mobile_stadium.ase` uchburchaklari bo‘yicha eski holatdan to‘pgacha chiziq `tribune02` bilan to‘silishi qayta hosil qilindi.

Yangi kamera stadion geometriyasini yashirmasdan yuqori tribuna oldida qoladi: Y chegarasi −54 m. Yaqin yon chiziqda kamera beton ortiga chekinish o‘rniga pastga qarash burchagini o‘zgartiradi. Masofa 28–40 m, balandlik 12.5–18.5 m, FOV 25–30°. Odatiy zoom/height/FOV qiymatlari 33 m / 14.5 m / 27° ga mos keladi. Burchak sozlamasi darvoza yaqinidagi yon burilishga ulanadi, eng ko‘pi 12°; mavjud burchak sozlamasi nol bo‘lsa burilish ham nol.

Kuzatish aniq kritik so‘nuvchi prujina bilan yumshatiladi. Hujum yo‘nalishi oxirgi tegish jamoasidan emas, native silliqlangan to‘p egaligidan olinadi. To‘pga yaqin haqiqiy to‘p egasi faqat XY kuzatishning 20 foiziga ta’sir qiladi. Baland to‘p, maydondan chiqish va vaziyat qayta boshlanishi hisobga olinadi. Mobil yo‘lda foydalanilmaydigan kompyuter kamerasi hisoblari chetlab o‘tiladi. Gol, takroriy lavha va kirish taqdimotining o‘z yo‘llari saqlanadi.

## Ortiqcha ishni kamaytirish

- Boshqaruv va pressing belgilari chizilishida har kadrdagi GL holatini o‘qish olib tashlandi. Ularning oxiridagi holat aniq o‘rnatiladi; renderer tekstura keshi ham muvofiqlashtirildi. HDR to‘liq ekranli keyingi o‘tishning culling holati qayta o‘rnatiladi.
- Tugmalar geometriyasi va VBO avlodi keshlanadi. Holat o‘zgarmasa vektor qayta yig‘ilmaydi va `glBufferData/glBufferSubData` chaqirilmaydi. Har kadrdagi mavjud ikkita chizish chaqiruvi qoladi.
- Java faqat ko‘rinadigan holat, barmoq, tugma, kuch shkalasi, ekran o‘lchami yoki hayot sikli o‘zgarganda geometriyani tayyorlaydi. Bir vaqtning o‘zida bir necha kuch shkalasi ham alohida kuzatiladi. Kirish buyrug‘i geometriya yig‘ilishidan oldin native dvijokka yetkaziladi.
- Jonli HUD tekshiruvi 250 ms, menyu va taqdimot 100 ms. Native serializatsiya o‘zgargan asosiy holat bo‘yicha yoki 500 ms da yangilanadi; tezkor boshqaruv atomlari bu cheklovdan oldin yangilanadi. Tablo faqat ko‘rinadigan maydonlari o‘zgarganda qayta chiziladi.
- MentalImage futbolchi vektorlari uchun 24 elementlik sig‘im ajratadi. Bu qayta ajratishlarni kamaytiradi; barcha xotira ajratishlari yo‘qoldi degan da’vo qilinmaydi.
- Yakuniy dasturiy sRGB aylantirishdagi `pow` uchta `sqrt` orqali yaqinlashtirildi. 1 000 001 qiymatda eng katta o‘lchangan xato **0.000968781**: hujjatdagi `<0.0008` da’vosidan katta, lekin 8 bitli rangning bir pog‘onasining 0.248 qismidan kichik. Haqiqiy shader chiqishlari sinovida eng katta farq 1 rang pog‘onasi; apparat gamma yo‘lida farq 0. Shaffoflik va kesish maskalari bir xil.

## Qo‘llanmagan noto‘g‘ri taklif

Hujjat tribuna odamlarining qo‘shni portretlarini pikselning 92 foizida tashlab yuborishni taklif qiladi. Amaldagi `portraitU=(seat-id-0.5)*0.5172+0.5` formulasi bo‘yicha qo‘shni portretlar joyning taxminan 0.4667 gacha yoki 0.5333 dan keyingi qismlarida ham mavjud. Faqat o‘rtadagi taxminan **6.65%** qismda qo‘shnilar avtomatik chetga chiqadi. Taklif odamlarning tana/qo‘l qismlarini yo‘qotishi mumkin. Shu sabab crowd materiali, odamlar soni va ularning uchta namuna olish yo‘li saqlandi.

## Tekshiruv natijalari

- **O‘tdi:** 2700 kamera zona/ekran nisbati/sozlama kombinatsiyasi dvijokning haqiqiy proyeksiya matritsalari bilan; baland to‘p, 10/20 ms qadamlar uyg‘unligi, almashuvchi to‘p egaligi va qayta boshlash.
- **O‘tdi:** haqiqiy stadion uchburchaklarida 450 ta to‘p/futbolchi ko‘rish yo‘li ochiq. Eski kamera `tribune02` bilan to‘silishi mustaqil qayta hosil qilindi.
- **O‘tdi:** ishlab chiqarishdagi canvas funksiyasi: o‘zgarmagan 1000 kadrda nol qayta yig‘ish/yuklash; yangi avlod va kontekst qayta yaratilganda bitta yuklash; ikkita draw; yakuniy GL holati.
- **O‘tdi:** 1250 ta bo‘sh Java so‘rovida geometriya qayta yig‘ilmadi. Harakat, bosish/qo‘yish, bir vaqtdagi kuch shkalalari, pause, ekran/inset, resume, HUD maydonlari va 250/100 ms tartibi tekshirildi.
- **O‘tdi:** haqiqiy shaderlarni ulash, float/packed framebuffer, gazon, beton AO, soyalar, pressing chuqurligi, klub ranglari; 3 145 728 rang kanali eski/yangi mobil shader bilan solishtirildi. Bu kompyuterning SwiftShader muhitida bajarildi.
- **O‘tdi:** eski gameplay tuzatishlari uchun aynan koddan olingan usullar, haqiqiy native kirish, buferlangan harakatlar, pas/zarba, pressing, qiyinlik, SQL saqlanishi va musobaqa davom ettirish regressiyalari. Kamera taqdimoti va quaternion uzluksizligi ham o‘tdi.
- **O‘tdi:** barcha Java manbalari, gesture/lifecycle, haqiqiy menyu chizish va besh qiyinlik tanlovi. ARM64 va ARM32 native kutubxonalari yangidan tekshirilib yig‘ildi; avvaldan mavjud ogohlantirishlar yakuniy yig‘ilishni to‘xtatmadi.
- **O‘tdi:** APK yuqoridagi sinovlardan keyin yig‘ildi. Imzo, ZIP alignment, 2026.20.2 / 25, ilova ID, ARM64/ARM32, aynan joriy kutubxonalar va shader/stadion/resurs hash’lari tasdiqlandi.

**APK SHA-256:** `7267eb59cdd8df54b11d352649222e75953c192e5247e0b6654ff59b6925004e`

## Saqlangan qismlar va tekshiruv chegarasi

2026.20.1 dagi qabul qilish, pressing, to‘g‘ridan-to‘g‘ri joystick, pas/zarba va besh qiyinlik tuzatishlari regressiya sinovlaridan o‘tkazildi. Fizika kuchlari, animatsiya kliplari, Root Motion, futbolchi modellari, stadion geometriyasi, teksturalar, odamlar soni, ekran sifati sozlamalari va saqlangan musobaqalar o‘zgartirilmadi. Kamera/performance bazasidagi 1470 mavjud fayldan 1457 tasi baytma-bayt bir xil, 13 ta ruxsat etilgan fayl o‘zgardi; yangi yordamchilar alohida sinovga ega. Asl V20 va 460 yozuvli model/animatsiya/fizika nazorati ham mavjud.

**Telefon ulanmagan.** Ushbu natijalar kompyuterdagi haqiqiy kamera matritsasi, stadion geometriyasi, native kod bo‘laklari, Java yordamchilari va dasturiy WebGL sinovlaridir. Telefonda uchrashuv, termal barqarorlik va FPS o‘lchanmadi. 60 FPS yoki shayderning “4 baravar tezlashishi” kafolatlanmaydi. Yig‘ilgan APK debug imzoli; imzo va kutubxonalar tekshiruvdan o‘tkazilgan.

To‘liq jurnallar: `evidence/repair_2026_20_2/`. Oldingi bosqich hisoboti: `REPAIR_2026_20_1_UZ.md`.

## Qayta tekshirish

Windows, JDK 17, Android SDK 34, NDK 23.1.7779620, CMake 3.22.1, Node va Zig 0.13 bilan:

```powershell
./project/tests/verify_camera_perf.ps1 -Zig C:/path/to/zig.exe
./project/tests/verify_repair.ps1 -Zig C:/path/to/zig.exe -HostOnly
./project/verify_mobile.ps1 -Abi arm64-v8a
./project/verify_mobile.ps1 -Abi armeabi-v7a
# Faqat yuqoridagi tekshiruvlar o‘tgandan so‘ng:
./project/build_verified_apk.ps1
./project/tests/verify_apk.ps1
```

Shader sinovi mavjud Microsoft Edge’ni headless SwiftShader bilan ishlatadi. Kamera sinovlari dvijokning haqiqiy view/projection matritsalariga tayanadi; stadion tekshiruvi yetkazilgan ASE geometriyasini o‘qiydi. Canvas sinovi hozirgi manbadan aynan draw/destroy funksiyalarini oladi. Avvalgi muallif papkalari yoki eski ZIP fayllari testlarni ishga tushirish uchun kerak emas.
