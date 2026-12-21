# 2026.20.17 — xariddan keyingi 3D taqdimot va match kirishi

Futbolchini bozorda bosish ma'lumot oynasini ochadi. Asl 3D chiqib kelish taqdimoti faqat xarid muvaffaqiyatli saqlangandan keyin bir marta boshlanadi. Ronaldo personajining yo'qolgan qorachig'i asl ko'z UV koordinatalarini to'g'ri takrorlash bilan tuzatildi; model va tekstura baytlari saqlandi.

Kamera joriy v20.16 sozlamasidan 1.5% pasaytirildi: standart 20.0 m → 19.7 m. Match kirishi: 70 m tepadan ravon tushish, jamoa logolari/nomlari/VS banneri, burchakdagi sekin kamera ustida haqiqiy asosiy tarkib kartochkalari, keyin jonli kameraga ravon o'tish. Muxlislar portret kadrlari olib tashlandi.

Bu alohida loyiha nusxasi foydalanuvchining yangi v20.16 manbasiga asoslanadi; avvalgi v20.8 yoki boshqa chat loyihasi ustiga yozilmagan. Telefon ulanmagan, jonli qurilma/GPU/FPS sinovi bajarilmagan. Ko'z taqqoslash rasmlari haqiqiy model, pose va teksturaning kompyuterdagi offline chizmasidir. Quyidagi bo'limlar eski versiyalar tarixidir.

# 2026.20.15 changes

See REPAIR_2026_20_15_UZ.md and V20_15_CHANGED_FILES.json. Modified source backups: history/pre_pressshot_20_15/. Earlier player assets and the core ball integrator retained.

- modified: MODIFICATIONS.md
- modified: NOTICE-UFG.md
- added: REPAIR_2026_20_15_UZ.md
- modified: THIRD_PARTY_ASSETS.md
- added: evidence/v20_15/PHONE_LIMITATION.txt
- added: evidence/v20_15/all-final.txt
- added: evidence/v20_15/arm64-v8a_build.json
- added: evidence/v20_15/arm64-v8a_prior_build.json
- added: evidence/v20_15/armeabi-v7a_build.json
- added: evidence/v20_15/armeabi-v7a_prior_build.json
- added: evidence/v20_15/flights.csv
- added: evidence/v20_15/native32.txt
- added: evidence/v20_15/native64.txt
- added: evidence/v20_15/native_build_procedure.py.txt
- modified: project/app/build.gradle
- modified: project/app/src/main/assets/licenses/MODIFICATIONS.md
- modified: project/app/src/main/assets/licenses/NOTICE-UFG.md
- modified: project/app/src/main/assets/licenses/THIRD_PARTY_ASSETS.md
- modified: project/build_verified_apk.ps1
- modified: project/tests/UFGDribblePressCases.cpp
- modified: project/tests/UFGDribblePressFixture.hpp
- modified: project/tests/UFGFinishCases.cpp
- modified: project/tests/UFGFinishFixture.hpp
- added: project/tests/UFGPowerPlayCases.cpp
- added: project/tests/UFGPowerPressCases.hpp
- added: project/tests/reference_pressshot_20_15.json
- modified: project/tests/verify_apk.ps1
- modified: project/tests/verify_balance_scope.js
- modified: project/tests/verify_camera_perf_scope.js
- modified: project/tests/verify_cinema_scope.js
- modified: project/tests/verify_current_scope.js
- modified: project/tests/verify_dribble_press_behavior.js
- modified: project/tests/verify_dribble_press_scope.js
- modified: project/tests/verify_finish_scope.js
- modified: project/tests/verify_market_scope.js
- modified: project/tests/verify_match_assets.js
- modified: project/tests/verify_media_scope.js
- modified: project/tests/verify_modification_inventory.js
- added: project/tests/verify_powerplay_behavior.js
- added: project/tests/verify_pressshot_scope.js
- modified: project/tests/verify_repair_scope.js
- modified: project/tests/verify_reveal_scope.js
- modified: project/tests/verify_rig_scope.js
- modified: project/tests/verify_room_scope.js
- modified: project/tests/verify_v16_scope.js
- modified: project/tests/verify_v18_scope.js
- modified: project/tests/verify_v19_scope.js
- added: project/tests/verify_v20_15.ps1
- modified: project/tests/verify_v20_scope.js
- modified: project/tests/verify_vector_scope.js
- modified: project/tests/verify_visual_room_scope.js
- modified: upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.cpp
- modified: upstream/League-Soccer-master/src/onthepitch/AIsupport/AIfunctions.hpp
- modified: upstream/League-Soccer-master/src/onthepitch/match.hpp
- added: upstream/League-Soccer-master/src/onthepitch/mobilepowerplay.hpp
- modified: upstream/League-Soccer-master/src/onthepitch/player/controller/humancontroller.cpp
- modified: upstream/League-Soccer-master/src/onthepitch/player/controller/playercontroller.cpp
- modified: upstream/League-Soccer-master/src/onthepitch/player/controller/strategies/offtheball/goalie_default.cpp
- modified: upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid.cpp
- modified: upstream/League-Soccer-master/src/onthepitch/player/humanoid/humanoid_utils.cpp
- modified: upstream/League-Soccer-master/src/onthepitch/team.cpp
