# UFG Football 2026.20.8 — tekshiruv hisoboti

APK: **UFG_Football_2026_v20_8_Repaired.apk**. Versiya **2026.20.8 / 31**, ARM64 va ARMv7. Hajm: 199.59 MiB. Eski v20.7 APK o'zgarmagan. APK imzosi, versiyasi, kutubxonalari va aktivlari tekshirildi.

## Xonaga ulanish

Qidiruv bir xil xonani takroriy ko'rsatib, ustma-ust oynalar ochishi mumkin edi. Xona ochilmagan holatda ba'zi status/IP hodisalari tashlab yuborilgan. Tez takroriy bosishlar faol transportning javoblarini bekor qilishi mumkin edi. Bular tuzatildi: takrorlar olib tashlandi, bitta xona tanlash oynasi, qidiruvni bekor qilish va qayta so'rov, darhol ko'rinadigan ulanish holati, 12 soniyali himoya muddati va aniq xato xabarlari qo'shildi. Ruxsat, vaqt tugashi, noto'g'ri IP, eski APK va uzilish holatlari ko'rinadi.

Asl Java transporti bilan haqiqiy mahalliy TCP/UDP sinovlari o'tdi: ikkala tarkib, 100 ta tartibli bosish/qo'yib yuborish, eng yangi kadr/HUD, uzilish va qayta ulanish, yaroqsiz paket chegaralari. Asl UFGRoomController kodi mezbon va mehmon tomonda 36 tadan tez bosish va eski dialog javobidan keyin ham TCP orqali nativePeer hodisasini bir marta yetkazdi. Asl native RoomEvents kodi qidiruv/status/IP, Begin/Peer tartibi, tarkib va xatolar bilan sinovdan o'tdi.

**Ikkala telefonga aynan shu APK o'rnatilishi kerak.** Bir telefon hotspot ochadi; ikkinchisi unga ulanadi. Mezbon xona yaratadi. Do'sti qidiruvdan tanlaydi yoki mezbon ekranidagi mahalliy IP ni kiritadi. Keyin mezbon o'yinni boshlaydi.

## Kamera va tasvir

Kamera: 13.8 m balandlik, 28.5 m masofa, 20.5° FOV; maydon chetida 22.5° gacha yumshoq kengayish. 3672 statik va 15660 harakat proyeksiyasi, 900 stadion to'sig'i tekshiruvi o'tdi. 10 ms dagi eng katta siljish 0.3532 m, burilish 0.2605°. Maxsus telefon formatidagi sinovlarda 6 yaqin futbolchi, 4:3 da 4 futbolchi va kamida 16.03 m kenglik saqlandi. Bu har qanday jonli holatda qat'iy futbolchi soni yoki 1.9x o'lcham kafolati emas.

Gazon iliq yashil rangga o'tdi; chekka qorayishi 5%, neytral oq chiziqlar yorqinroq. Asl suratdagi 453032 gazon pikseli sinovida yorqinlik 1.342x, kuygan piksel 0. Tuproq, shaffoflik, desktop va boshqa materiallar himoyalangan. 655360 desktop pikseli aynan saqlangan. Shader/gamma sinovlari o'tdi.

Hajmli rangli tugmalar, kumush joystik, yo'nalish/zarba yoyi, kattaroq Sprint va yashil taymer qo'shildi. 3072 holatda 35352/36000 Java float ishlatildi; native cheklov 48192/49152. O'zgarmagan 1000 kadrda qayta yuklash bo'lmadi. To'rt ekran nisbatida tekshirildi.

## Saqlangan mantiq

Oldingi ko'rsatmaga muvofiq faqat gol urgan futbolchi burchakka sekin yugurib SIUU qiladi. Jamoadoshlar quchoqlashi yoki raqib sahnalari qaytarilmadi. 7600ms sahna, 68cm yarim burilishli sakrash, oyoq tayanchi, kamera va replay/skip sinovlari o'tdi. Bu yangi yozib olingan mocap emas; mavjud skelet/animatsiya asosida ishlaydi.

Transfer, qarz, zaxiraga xarid qilish, tarkibni saqlash, uchta tez Sprint bosish va odatiy yaqin to'p nazorati regressiyalari o'tdi. Asl fizikani himoyalovchi 460 yozuvli baseline qayta yaratilmagan. V20.8 da 1465 asosiy fayl aynan saqlandi, 18 asosiy fayl o'zgardi, 1 asosiy fayl qo'shildi; jami 20 mavjud fayl o'zgarishi aniq hash bilan ruxsat ro'yxatiga kiritildi.

## Qurilmadagi tekshiruv chegarasi

ADB ro'yxatida telefon yo'q. Ikki haqiqiy telefondagi hotspot/Wi-Fi o'yini va telefon FPS o'lchanmagan. Kompyuterdagi sinov natijalari ularga tenglashtirilmaydi. Ilgari foydalanuvchida kuzatilgan muammoning yagona sababi aynan shu bo'lgan deb da'vo qilinmaydi; topilgan javobsiz qolish yo'llari tuzatildi va sinovlar bilan tekshirildi.

ZIP oldingi ko'rsatmaga binoan keyinga qoldirilgan. Asl va avvalgi arxivlar saqlangan.

SHA-256: 45905c5487536998e0e87c908da664bab1ffaf25fc1eda3327471960a45cde98
