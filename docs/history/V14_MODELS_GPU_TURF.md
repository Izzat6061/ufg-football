# V14 — model, GPU va gazon tuzatishlari

Android versiya: 2026.14.0 (17). Ishlab chiqarish paketi: `com.gameplayfootball.game`.

## O‘zgargan qismlar

- Yangi taqdim etilgan Ronaldo FBX modeli glTF orqali native formatga o‘tkazildi. Yuz/hair/eye geometriyasi va UVlari manbaga mos; noto‘g‘ri vertikal tekstura yo‘nalishi tuzatildi. 33 047 uchburchak saqlangan.
- Ronaldo futbolkasi, shortigi va getrasi sotib olgan klubning haqiqiy uy/mehmon forma resursiga ulanadi. Yuz, soch, ko‘z, teri va buts teksturalari forma bilan bo‘yalmaydi. Bozor kartasi va saqlangan futbolchi IDsi o‘zgarmaydi.
- Barcha 17 donor modelining torso–yelka–qo‘l va son birikmalari qayta moslandi. Umumiy 394 125 uchburchak saqlangan; decimation yo‘q. Animatsiya fayllari, skelet, klip davomiyligi, Root Motion va to‘p fizikasi o‘zgarmagan.
- Android donor modellarining linear-blend skinning hisobi GPU vertex shaderga ko‘chirildi. Har kadr katta vertex buffer uzatilmaydi; faqat mavjud 13 bo‘g‘im transformatsiyasi uzatiladi. CPU fallback saqlangan. Ko‘rinayotgan o‘yinchilar yarim kadr chastotasiga tushirilmaydi.
- Muxlis atlasida har bir odam alohida katakda saqlanadi: Lewis, Ch41 ayol va Remy. Har o‘rindiqda model, faza, tezlik va o‘tirish/turish alohida tanlanadi. Qo‘shni uchta siluet qo‘llarini kesmay birlashtiriladi. 1428 tribuna panelining UV chetlari tekislangan. Old qator Lewis 3D modellarining orasida Ch41 atlas ayol ko‘rinadi; bu variantga hali alohida 3D VAT modeli qo‘shilmagan. Asosiy `Woman_01` donorda rigsız/teksturasiz bo‘lgani uchun o‘chirilgan, Ch41 esa tayyor teksturali ayol variantidir.
- Gazonning asl tekstura fayllari o‘zgarmagan. Mavjud rangga 0.94 exposure va 0.85 saturation filtri qo‘llanadi; rangli qatlam qo‘shilmaydi. Davriy past-chastota filtri sampling shovqinini kamaytiradi. 5.5 metrli yumshoq o‘rish yo‘nalishi shaderning ±14% neytral yorug‘lik reaksiyasida hisoblanadi. Oq chiziqlarga bu effekt tatbiq etilmaydi.
- O‘yinchilar ostida bitta qo‘shimcha chizish chaqirig‘i bilan yumshoq kontakt/kapsula uslubidagi yer soyalari bor. Bu to‘liq skelet shadow-map/CSM emas.
- Ikki beton tribuna uchun 64 ta cosine-hemisphere nur bilan offline AO hisoblandi (6248 statik to‘siq uchburchagi, 4590 burchak namunasi, o‘rtacha yorug‘lik koeffitsiyenti 0.795). Neytral soya bo‘sh UV.z kanalida saqlanadi: qo‘shimcha tekstura, sampler yoki draw-call yo‘q. Bu Blender tekstura lightmapi yoki har muxlis uchun dinamik soya emas; real statik geometriya burchaklarining oldindan hisoblangan vertex AO si. Original geometriya, normallar va UV.xy SHA256 testi bilan saqlangani tekshirildi. Muxlis animatsiyalari bundan mustaqil faza/tezlikda ishlaydi.
- Boshqaruv tugmalari yupqaroq va shaffofroq. Telefonda kuzatilgan klassik joylashuv: zarba yuqori o‘ng, vrazrez yuqori chap, pas/tezlanish pastki qatorda. Tegish nishonlari kattalashtirilgan, joystik 60% surilishda to‘liq yugurish niyatiga yetadi. Multi-touch, ruscha tugmalar va native input saqlangan.
- «Вразрез» alohida 35–45° yarim-burchak konusidan jamoadosh tanlaydi. Normallangan yo‘nalish/masofa/bo‘sh joy vaznlari 0.4/0.4/0.2; qo‘shimcha yo‘l xavfi va 1 metr ichidagi markirovka jarimasi bor. 180 ms gacha tap yaqinroq manzilga, 180–650 ms ushlash uzoqroqqa ustuvorlik beradi; joystik kuchi masofa niyatining 25% ini boshqaradi. Oddiy hold kuchli pastki pas bo‘lib qoladi, avtomatik navесga aylanmaydi. Bir adresat tepish davomida qulflanadi, kontakt paytida uning tezligi va himoyachilar holati qayta olinadi; lead yon tomonga ko‘pi bilan 1.8 m tuzatiladi va maydon ichida qoladi. Konusda jamoadosh yo‘q bo‘lsa to‘p ushlab qolinadi. Bu pasni kafolatlamaydi: raqib hali ham to‘pni olib qo‘yishi mumkin. Animatsiya/tegish kadri, oddiy pas va PC boshqaruvi o‘zgarmagan.
- Taqdimotning oldingi stadion, muxlislar va maydon panoramasi saqlangan; futbolchilarga qo‘shimcha yaqinlashtirish bekor qilindi. Kamera taqdimotdan qaytishda quaternion belgisi uzluksizligi saqlanadi; keskin sahna almashishlari vaqt buferida o‘zaro aralashtirilmaydi. Bu faqat kamera; animatsiya interpolatsiyasi o‘zgarmaydi.
- Yuqori grafika 2400×1080 gacha haqiqiy pikselda chizadi. Yengil/muvozanatli rejimlar 1280/1600 uzun tomon chegaralarini saqlaydi. Yuqori aniqlik ko‘proq GPU vaqtini talab qiladi; oldingi FPS sonlari aynan o‘lchangan sozlamalarga tegishli.

## O‘lchov va chegaralar

USB orqali ulangan M2101K6P (Android 13) telefonida, alohida `.test` paketida tekshirildi. Asosiy ilova ma’lumoti va saqlangan mavsumlar o‘zgartirilmadi.

GPU o‘tkazishning dastlabki A/B sinovida, bir xil 30 FPS/yengil sozlamada eski APK taxminan 14.6 FPS (p95 ~100 ms), GPU varianti 30.0 FPS (p95 33.36 ms, 126 kadrda 50 ms dan uzun kadr yo‘q) berdi. Bu keyingi Full HD va yangi muxlis/AO o‘zgarishlaridan oldingi taqqoslashdir.

Yakuniy variant 60 FPS/yuqori, haqiqiy 2400×1080 rejimida qayta o‘lchandi: matchdagi 127 kadr namunasi 36.17 FPS, p95 33.42 ms, 50 ms dan uzun kadr yo‘q. Boshqa sahnalarda taxminan 27–38 FPS kuzatildi. Barqaror 60 FPS hali yo‘q. Ushbu o‘lchovlar ekran videosi yozilmayotgan paytda SurfaceFlinger taqdimot vaqtlaridan olingan; qisqa namuna butun match yoki boshqa telefonlar uchun kafolat emas.

318 985 vertex bo‘yicha ishlab chiqarishning haqiqiy rang va depth vertex shaderlari tekshirildi: eski affine hisobdan maksimal pozitsiya farqi 0.000000275 metrdan kichik. Input logida joystik `x=1` bo‘lib turganda pas (`mask=1`) va zarba (`mask=2`) alohida ikki-barmoqli hodisalarda tasdiqlandi. Yakuniy telefonda joystik bilan «Вразрез» tap `charge=0.15`, hold `charge=1.0` yetib bordi; hold sinovida passer 10 dan receiver 3 ga, 17.23 m masofadagi jamoadosh tanlangani native logda tasdiqlandi. Tap yo‘nalishida adresat yo‘q holat va ikki xil bosishning bir xil tarkibda yaqin/uzoq adresat tanlashi alohida C++ regressiya testida tekshirildi. Bu har bir pas albatta manzilga yetib borishini bildirmaydi.

`previews/V14_Ronaldo_Face.png`, `V14_Ronaldo_Kits_Posed.png`, `V14_All_Players_Posed.png` — offline model tekshiruv rasmlari, telefondagi skrinshot emas. `V14_Phone_Crowd_AO.png` va `V14_Phone_Match.png` esa haqiqiy telefon tasvirlari. Shader AO testi oq betonning 207,207,207 dan 152,152,153 gacha neytral soyalanishini va maydon rangiga ta’sir qilmasligini tekshiradi.

## Qayta tekshirish

`project/tests/verify_v14.ps1 -Zig <zig.exe>` — SQL mavsumlari, vektorlar, asl animatsiya/physics baseline, yuz/forma bog‘lanishi, gazon, muxlis yuklanishi, haqiqiy shader va GPU hisob ekvivalentligi. GPU test uchun Playwright va Edge kerak; `NODE_PATH` Playwright joylashgan modul katalogini ko‘rsatishi lozim.

`project/build_verified_apk.ps1` — ARM64 va ARM32ni qayta yig‘ib, ishlab chiqarish APKsini tayyorlaydi. Keyin `project/tests/verify_apk.ps1` joriy native kutubxonalar, asset hashlar, versiya, imzo va alignmentni tekshiradi. `.test` APK yakuniy tarqatma emas.

Yangi Ronaldo qayta importi: `project/model_sources/ronaldo_v14.glb`, `project/tools/prepare_ronaldo_model.js`, `club_kit_uv.js`, `club_shirt_uv.js`, `import_donor_players.js`. Model muallifligi/litsenziyasi original taqdim etilgan aktiv egasida qoladi.
