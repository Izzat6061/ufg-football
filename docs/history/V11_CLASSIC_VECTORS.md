# UFG v11 — Classic mobil boshqaruv va C++ vektorlar

APK: 2026.11.0, versionCode 14, com.gameplayfootball.game, Android 7+,
ARM64 va ARM32. v10 dagi donor modellar, kartochkalar va transfermarket saqlandi.

## Boshqaruv

KONAMI Classic qo'llanmasi asosida to'rtta tugma qoldirildi: tepada KESMA PAS,
o'ngda ZARBA, pastroqda PAS va SPRINT. Tugmalar shaffof, chetlari sodda.
Himoyada ular TO'SISH, PODKAT, ALMASHTIRISH va SPRINT/PRESSga almashadi.

- PAS / KESMA PAS: tegib qo'yish — yerlatib pas; yuqoriga/pastga yoki o'ngga
  surish — baland uzatma; chapga surish — kuchliroq pas.
- PAS svaypi va UZOQLASHTIR bir xil native baland-tepish kanalidan foydalanadi:
  o'z yarmida kuchli oldinga-tepaga uzoqlashtirish, raqib yarmida markaziy yoki
  uzoq ustun tomonidagi hujumchiga yumshoq naves.
- ZARBA: ushlab qo'yish — kuch; yuqoriga surish — mavjud chip modifikatori;
  pastga surish — mavjud aylantirish modifikatori. Suyak/klip o'zgartirilmagan.
- PRESSni ushlash yoki TO'SISH: raqibni kuzatish, to'pga yuzlanish, taxminan
  1.75 m masofa. PRESSni yonga surish — Match-up, yuqoriga — mavjud jamoaviy bosim.
- Joystick va tugma alohida barmoqlar bilan bir vaqtda ishlaydi. Pas endi
  Classic tap/flickni farqlash uchun barmoq ko'tarilganda bir marta yuboriladi:
  avval yerlatib pas, keyin navеs degan ikki buyruq ketmaydi. Qo'shimcha native
  500 ms kutish yoki pas uchun kuch yig'ish talab qilinmaydi.

Rasmiy manbalar (tekshirilgan 2026-10-15):
https://www.konami.com/efootball/en-us/page/new_controls
https://www.konami.com/efootball/en-us/page/overview
Topilgan rasmiy tasvir/Classic qo'llanmasi eski nomlangan sahifada; bu aynan
2027 buildining pikselma-piksel nusxasi yoki KONAMI kodi degan da'vo emas.

## C++ hisob-kitoblari

ZARBA kirishida xom analog vektorning uzunligi saqlanadi. Joriy hujum tomoniga
mos darvozaning ko'ndalang o'qi goalRight=(0,teamSide,0) olinadi. aim=dot(stick,
goalRight) [-1,1] bilan cheklanadi. Stik orqaga yoki yon tomonga qaragani uchun
to'p bevosita autga yo'naltirilmaydi: muvozanatli nishon ustunlar ichida.

Tugma paytidagi korpus yo'nalishi va tezlik saqlanadi. Kontakt paytidagi holat
bilan taqqoslanib, yomonrog'i hisobga olinadi: klipning avtomatik burilishi
orqa bilan berilgan zarba jarimasini yo'qotmaydi. Korpus burchagi va sprint
jarimasi tarqalishni oshiradi, kuchni kamaytiradi. Tarqalish har bir tepish
uchun alohida, ammo bir tepish davomida barqaror; umumiy o'yin RNGsi o'zgartirilmaydi.

Tepishning faqat yakuniy touchVec tezligi almashtiriladi. Og'irlik kuchi,
aerodinamik qarshilik, shamol va mavjud aylanishni oldindan hisoblash uchun
mavjud BallPhysics funksiyasi o'qish rejimida qo'llanadi. Ball.hppga faqat
joriy aylanishni o'qiydigan const getter qo'shilgan. Spin buyruqlari, kolliziya,
gol, hakam va to'p integratori o'zgartirilmagan. Burchak ostida/sprintdagi
zarba tashqariga ketishi mumkin; bu avtomatik gol mexanikasi emas.

Containment to'pga yuguradigan magnit o'rniga darvoza tomondagi 1.75 m joyga
mo'ljallanadi. Raqib tezligi bilan kuzatish, yumshoq tezlanish/tormozlanish,
yaqinlashish tezligi cheklovi, pas yo'lagini yopish va orqadan kelganda aylanib
oldinga o'tish bor. Avtomatik interfere/podkat so'rovi berilmaydi; PODKATni
alohida bosish avvalgidek ishlaydi. LOOKAT faqat mavjud movement command vektori.

Zonalar futbolchining X koordinatasi * jamoaning joriy tomoni bo'yicha aniqlanadi,
shu sabab ikkinchi taymda va mehmon jamoada teskari ishlamaydi. Naves nishoni
darvozabon maydoni yaqiniga cheklanadi va hujumchi harakatiga oldindan tuzatish
oladi. Uzoqlashtirish stikning juda kichik ta'siri bilan korpus yo'nalishiga
asoslanadi; o'z darvozasiga qarab tepishga qarshi xavfsiz oldinga og'ish bor.

## Himoyalangan va tekshirilgan qismlar

428 ta himoyalangan fayl/bo'lim SHA256 bo'yicha solishtiriladi:
animatsiya kliplari, skelet va donor meshlar, HumanoidBase, klip tanlash,
movement-smuggle/Root Motion hisoblari, humanoid_utils va fizik dvigatel.
Ball.hppdagi yagona const getter alohida ruxsatlangan farq. Animation Controller,
skelet animatsiyasi, klip davomiyligi yoki Root Motion sozlamasi o'zgartirilmagan.

Native sinovlar: 36 xil stik burchagi, ikkala hujum tomoni, analog mo'ljal,
muvozanatli/teskari korpus, sprint jarimasi va ustundan tashqari tarqalish;
gravitatsiya/drag/spin bilan erkin parvoz, uzoqlashtirish va naves; raqib yurib
to'xtashi va orqadan kelgan himoyachi aylanib o'tishi. Kuzatish sinovida masofa
1.750 m, to'xtagan raqib yonidagi tezlik 0 bo'ldi.

Java sinovlari: bir vaqtda joystick, tap/flick, erta yoki takroriy pas yo'qligi,
bosim/Match-up, turli ekran nisbatlari va v10 kartochkalari.

Bu hisob-kitob va kompyuter preview sinovlari. Telefon ulanmagan bo'lsa, haqiqiy
telefon matchi, aniq sezilish, FPS yoki issiqlik tekshirildi deb hisoblanmaydi.
Raqib, darvozabon, post va haqiqiy kolliziyalar baribir zarbani to'sishi mumkin.

Qayta tekshirish:
node project/tests/verify_vector_scope.js check
project/verify_mobile.ps1 -SkipNative
project/tests/verify_mobile_vectors.ps1 -Zig <zig.exe>
project/tests/verify_apk.ps1
