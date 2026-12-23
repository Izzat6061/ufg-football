# UFG Football 2027 (версия 2027.57.3)

Футбольная игра для Android на движке GameplayFootball / League Soccer (C++, SDL2, OpenGL ES) с интерфейсом на Java.

## Где что лежит

- `project/` — Android-проект: Java-интерфейс, JNI-код (`project/jni`), ресурсы и база игры (`project/app/src/main/assets`), тесты.
- `upstream/League-Soccer-master/` — исходники движка с изменениями UFG.
- `deps/` — SDL2, SDL2_image, SDL2_ttf и другие зависимости.
- `tools/` — сборка APK без Gradle, превью на ПК, съёмка трейлера (`tools/film`), инструменты для звука, мокапа и сборных.
- `docs/ENGINEERING.md` — как собирать и проверять, список изменений по версиям.
- Лицензии и авторы ресурсов: `project/app/src/main/assets/licenses/`.

## Сборка APK

```bash
ANDROID_HOME=/путь/к/android-sdk bash tools/build_apk_without_gradle.sh out
```

Также можно собрать через Gradle (`project/`). Перед этим создайте `project/local.properties` с `sdk.dir=...`.
