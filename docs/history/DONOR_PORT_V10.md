# UFG Fotball 2026 — v10 Donor Players & Transfermarket

Android versiya: 2026.10.0, versionCode 13. Paket: com.gameplayfootball.game.
Android 7+; ARM64 va ARM32. Oldingi v9.3 ustidan yangilash mumkin; o'chirib
qayta o'rnatish saqlangan karyerani yo'qotishi mumkin.

## Nimalar qo'shildi

- Donor Resources ichidagi barcha 13 ta rigli GLB futbolchi modeli native
  formatga o'tkazildi. Donordagi yuz, tana, soch va butsalar teksturalari
  saqlandi. Faol donor model tanlash qoidalari va eski model variantlari
  manifestda ko'rsatilgan. Maxsus modeli yo'q futbolchi donordagidek hammaga
  modelidan foydalanadi — har bir oddiy futbolchiga alohida real yuz yaratilmagan.
- 13 bo'g'imli mavjud skeletga moslashtirildi. O'yinning mavjud yugurish, pas,
  zarba va darvozabon animatsiyalari ishlatiladi; animatsiya fayllari almashtirilmadi.
- Klub libosi faqat kiyim materialiga qo'llanadi; yuz, soch va teri bo'yalmaydi.
  Hakamlarning eski modeli saqlandi.
- Donorning 15 ta asl avatar PNGsi va 12 ta asosiy bozor kartochkasi olindi.
  Mbappe, Vini, Bellingham va qolgan maxsus modellar ham ishlatilishi uchun donor
  Real Madrid tarkibidan yana 10 ta takrorlanmaydigan kartochka qo'shildi: jami 22.
  Kartochka ism/reyting/pozitsiya/statistika/narx/avatar/model/native ID bilan bog'langan.
- Transfermarket: qidirish, batafsil karta, xaridni tasdiqlash, klub tarkibi,
  asosiy 11 talikka qo'yish, sotish va qayta xarid qilish. Donordagidek zaxiradan
  90% narxda sotiladi; tarkibda kamida 14 futbolchi qoladi. Oxirgi darvozabon,
  takroriy xarid, yetarli bo'lmagan byudjet/maosh va 40 kishilik limit himoyalangan.
- Xarid/sotuv mavjud karyera saqlash tizimidan foydalanadi. Saqlash muvaffaqiyatsiz
  bo'lsa, pul va tarkib qaytariladi. Mavjud o'yinchilar bazada takrorlanmaydi:
  Messi, Ronaldo, Sergio Ramos, Modric va boshqalar mavjud native IDga ulanadi.
- Xarid haqiqiy karyera match tarkibiga kiradi. Tezkor o'yin tarkiblari global
  almashtirilmaydi. Oldingi joystick/pas/kamera/gazon/muxlis tuzatishlari saqlandi.

## Qanday ishlatiladi

1. Bosh menyudan TRANSFERni oching.
2. Xarid qilish uchun klub egasi (Owner/GM) karyerasini yarating yoki davom ettiring.
   Mavjud karyera byudjeti saqlanadi; bepul qo'shimcha pul berilmaydi.
3. Kartochka → XARID QILISH → tasdiqlash. Futbolchi zaxiraga qo'shiladi.
4. MENING KLUBIM → kartochka → ASOSIYGA → kerakli joy. Darvozabon faqat 1-joyga.
5. Sotish uchun avval boshqa futbolchini uning asosiy joyiga qo'ying, keyin
   zaxiradagi kartochkani ochib SOTISHni bosing.

## Tekshiruv va cheklovlar

- ARM64/ARM32 native C++ va Android Java yig'ilishi muvaffaqiyatli.
- 13 model: 288279 jami uchburchak, chegaralar, 13 bo'g'im vaznlari, material
  fayllari, buzilgan/truncated faylni rad etish tekshirildi.
- Mavjud pas/zarba animatsiyalaridan donor meshlariga pose qo'llash va mobil
  shader bilan kompyuterda tasvir tekshiruvi o'tkazildi. Bu to'liq telefon match
  sinovi emas.
- Haqiqiy SQLite karyera saqlash/qayta yuklash, xarid/sotuv/qayta xarid,
  byudjet/maosh/ownership himoyalari, native tarkib IDlari tekshirildi.
- Mavjud bazaga idempotent migratsiya va qayta ishga tushganda bir xil IDlar
  tekshirildi. Mavjud foydalanuvchi bazasi yoki karyera almashtirilmaydi.
- Donor avatarlar, kartochka oynalari, modal tegish chegaralari va turli ekran
  nisbatlari; oldingi multitouch/joystick testlari ham tekshirildi.
- Modellar va teksturalar faqat kerak bo'lganda yuklanadi; umumiy resurslar
  keshlanadi, indeksli meshlar qayta ishlatiladi. Unity runtime qo'shilmagan.
  Asl uchburchaklar va yuz teksturalari saqlangan. Bu barcha telefonlarda
  bir xil FPS yoki xotira sarfi kafolati emas.
- ADBga telefon ulanmagan: haqiqiy qurilmada ishga tushirish, to'liq match,
  FPS, issiqlik va uzoq davom etuvchi xotira sinovi hali o'tkazilmagan.

Donor o'qish uchun ishlatildi, uning loyiha fayllari o'zgartirilmadi. Kelib
chiqish va GLB SHA256lar: assets/media/objects/players/donor/manifest.json;
avatar SHA256 va karta manbalari: assets/media/donor/catalog.json.

## Qayta yig'ish / tekshirish

project ichida Android SDK va JDK17 bilan: gradlew.bat :app:assembleDebug.
verify_mobile.ps1 -SkipNative: Java, multitouch va karta ekranlari.
tests/verify_apk.ps1: APK imzosi, versiya, ABI va donor asset SHA256lari.
tests/verify_shaders.ps1: ishlab turgan mobil shader yo'llari.
tests/verify_donor.ps1 -Zig <zig.exe>: native asset/bozor/SQLite migratsiya testlari.
project/tools/import_donor_players.js va import_donor_catalog.js donorni qayta
o'qish uchun; donor ildizi va chiqish assets katalogi argument sifatida beriladi.

Bu sinov/debug kalit bilan imzolangan APK; Play Store release paketi emas.
