UFG Football 2026.20.17 / 40 — ixcham to'liq Android manba

Eng so'nggi o'yinning C/C++ va Java kodi, Android loyihasi, barcha o'yin
resurslari, modellar, animatsiyalar, ovozlar, mahalliy kutubxona manbalari,
ARM kutubxonalari va litsenziya/kelib chiqish yozuvlari saqlangan.
O'yin sifati va resurslari o'zgartirilmagan. APK alohida tarqatiladi.

Arxivdan chiqarilganlar: build/Gradle keshlari, yig'ilgan APK va oraliq
kutubxonalar, tarixiy nusxalar, ko'rik rasmlari, sinov hisobotlari,
eski upstream/data resurs takrori, upstream hujjat sayti, Android uchun
ishlatilmaydigan Xcode/VisualC loyihalari, SDL demo/test to'plamlari va
chiqarib olingan ARM kutubxonalarini takrorlovchi Swappy AAR konteyneri.
Loyiha testlarining kodi saqlangan; tarixiy fayllarni talab qiladigan
eski regressiya testlari uchun oldingi to'liq arxiv kerak bo'lishi mumkin.
Arxiv ichida oldingi katta SOURCE_ZIP qo'llanmalari yo'q; joriy ko'rsatma shu.

Windows'da APK yig'ish:
1. JDK 17, Android SDK Platform 34, Android SDK Build Tools, NDK
   23.1.7779620 va SDK CMake 3.22.1 o'rnating. Gradle 8.13 wrapper mavjud.
2. ZIPni oddiy yozish mumkin bo'lgan papkaga to'liq oching.
3. PowerShell'da ochilgan UFG_Fotball_2026_v20_17 papkasiga kiring.
4. O'z JDK va SDK manzilingizni kiriting, masalan:
   $env:JAVA_HOME='C:/Program Files/Eclipse Adoptium/jdk-17.0.20.101-hotspot'
   ./YIGISH.ps1 -Sdk 'C:/Users/Sobirjon/AppData/Local/Android/Sdk'
5. Natija: project/app/build/outputs/apk/debug/app-debug.apk

Birinchi yig'ishda Gradle va Android plaginlarini yuklash uchun internet
kerak. Keshlar va shaxsiy imzolash kalitlari arxivga kiritilmagan.
Debug APK boshqa kompyuterda o'sha kompyuterning debug kaliti bilan imzolanadi.
YIGISH.ps1 ikki ARM arxitekturani manbadan yig'adi va APKga joylaydi.
Bu manba arxivini kichraytirish o'yinning mavjud APKsini o'zgartirmaydi.
