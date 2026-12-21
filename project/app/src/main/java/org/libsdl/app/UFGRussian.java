// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.LinkedHashMap;
import java.util.Map;

/** Mobile labels, including legacy-save notifications; player/club names stay intact. */
final class UFGRussian {
  private static final Map<String, String> LABELS = new LinkedHashMap<>();
  static {
    add("Jamoalarni tanlang", "Выберите клубы");
    add("Musobaqani yuklash", "Загрузить турнир");
    add("Yangi musobaqa", "Новый турнир");
    add("Xabarlar", "Почта");
    add("Joylashuv", "Расстановка");
    add("Futbolchilar", "Игроки");
    add("Rivojlanish", "Развитие");
    add("Taqvim", "Календарь");
    add("Turnir jadvali", "Турнирная таблица");
    add("Statistika", "Статистика");
    add("Klub boshqaruvi", "Управление клубом");
    add("Shartnomalar", "Контракты");
    add("Transfer bozori", "Трансферный рынок");
    add("Saqlash va yuklash", "Сохранить / загрузить");
    add("Uchrashuv", "Матч");
    add("Tur natijalari", "Результаты тура");
    add("Uchrashuvlar tarixi", "История матчей");
    add("Transfer takliflari", "Трансферные заявки");
    add("Matbuot anjumani", "Пресс-конференция");
    add("Liga tuzilmasi", "Дивизионы");
    add("Musobaqa yaratish", "Создать турнир");
    add("Erkin futbolchilar", "Свободные агенты");
    add("Mashg'ulot", "Тренировки");
    add("Yoshlar akademiyasi", "Академия");
    add("Mavsum", "Сезон");
    add("Stadion", "Стадион");
    add("Moliya", "Финансы");
    add("Xodimlar", "Персонал");
    add("Homiylar", "Спонсоры");
    add("Rahbariyat", "Совет директоров");
    add("UFG klub markazi", "Центр клуба");
    add("Yuklash", "Загрузить");
    add("Qo'llash", "Применить");
    add("Tasdiqlash", "Подтвердить");
    add("Asl holat", "По умолчанию");
    add("Hujumkor", "Атакующая");
    add("Himoyaviy", "Оборонительная");
    add("Yuqori bosim", "Высокий прессинг");
    add("Kutilmoqda", "На рассмотрении");
    add("Qabul qilingan", "Принято");
    add("Rad etilgan", "Отклонено");
    add("Murabbiy", "Тренер");
    add("Menejer", "Менеджер");
    add("Futbolchi", "Футболист");
    add("Klub egasi", "Владелец клуба");
    add("Yo'q", "Нет");
    add("Yoqilgan", "Включено");
    add("O'chirilgan", "Выключено");
    add("Gol!", "Гол!");
    add("Klub markazi", "Центр клуба");
    add("PAUZA", "ПАУЗА");
    add("Liga", "Лига");
    add("Karyera", "Карьера");
    add("UFG haqida", "Об UFG");
    add("Uchrashuv natijasi", "Результат матча");
    add("Jamoa rejasi", "План на матч");
    add("Transfer uchun klub egasi karyerasini oching.",
        "Для трансферов откройте карьеру владельца клуба.");
    add("Avval karyerada klub tanlang.", "Сначала выберите клуб в карьере.");
    add("Futbolchi ma'lumoti topilmadi.", "Данные игрока не найдены.");
    add("Bu futbolchi sizning tarkibingizda emas.", "Игрока нет в вашем составе.");
    add("Sotishdan keyin tarkibda kamida 14 futbolchi qolishi kerak.",
        "После продажи должно остаться не менее 14 игроков.");
    add("Sotishdan oldin boshqa futbolchini uning asosiy tarkibdagi joyiga qo'ying.",
        "Сначала замените игрока в основном составе.");
    add("Oxirgi darvozabonni sotib bo'lmaydi.", "Нельзя продать последнего вратаря.");
    add("Bu futbolchi allaqachon sizning klubingizda.", "Игрок уже в вашем клубе.");
    add("Tarkib limiti: 40 futbolchi.", "Лимит состава: 40 игроков.");
    add("Transfer byudjeti yetarli emas.", "Недостаточно трансферного бюджета.");
    add("Maosh byudjeti yetarli emas.", "Недостаточно зарплатного бюджета.");
    add("Saqlash amalga oshmadi. Byudjet va tarkib o'zgarmadi.",
        "Не удалось сохранить. Бюджет и состав не изменились.");
    add("Grafika", "Графика");
    add("Boshqaruv", "Управление");
    add("Asosiy jamoa", "Мой клуб");
    add("Jamoani tanlang", "Выберите клуб");
    add("Uy jamoasini tanlang", "Ваш клуб");
    add("Raqibni tanlang", "Выберите соперника");
    add("Jamoa", "Состав");
    add("Transfermarket", "Трансферы");
    add("Jamoalar", "Клубы");
    add("Uchrashuv sozlamalari", "Настройки матча");
    add("Uchrashuv pauzada", "Пауза");
    add("Musobaqalar", "Лига");
    add("Bosh sahifa", "Главная");
    add("O'YIN", "МАТЧ");
    add("Tezkor uchrashuv", "Товарищеский матч · без изменения сезона");
    add("KARYERA", "КАРЬЕРА");
    add("MUSOBAQALAR", "ЛИГА");
    add("JAMOA", "СОСТАВ");
    add("TRANSFER", "ТРАНСФЕРЫ");
    add("SOZLAMALAR", "НАСТРОЙКИ");
    add("YANGI MUSOBAQA", "НОВЫЙ ТУРНИР");
    add("Liga yoki kubokni boshlash", "Выберите лигу, клуб и начните сезон");
    add("DAVOM ETISH", "ПРОДОЛЖИТЬ");
    add("Saqlangan musobaqa", "Загрузить сохранённый турнир");
    add("Donor futbolchilar katalogi", "Трансферный рынок");
    add("BOZOR", "РЫНОК");
    add("MENING KLUBIM", "МОЙ КЛУБ");
    add("KARYERANI OCHISH", "ОТКРЫТЬ КАРЬЕРУ");
    add("Ism yoki pozitsiya bo'yicha qidirish", "Поиск по имени или позиции");
    add("ZAXIRADA", "В ЗАПАСЕ");
    add("XARID", "КУПИТЬ");
    add("BATAFSIL", "КАРТОЧКА");
    add("Klub tarkibi uchun avval karyerani oching.",
        "Создайте карьеру, чтобы управлять составом клуба.");
    add("Mos futbolchi topilmadi.", "Игроки не найдены.");
    add("Xaridlar karyeraga saqlanadi. Kartochkani bosib, asosiy tarkibga qo'ying.",
        "Трансферы сохраняются в карьере. Откройте карточку, чтобы изменить состав.");
    add("Katalog ochiq. Xarid uchun klub egasi karyerasini yarating yoki davom ettiring.",
        "Для покупки создайте или загрузите карьеру владельца клуба.");
    add("Sizning klubingiz · zaxira", "Ваш клуб · запас");
    add("Xarid qilish mumkin", "Доступен для покупки");
    add("TEZLIK", "СКОРОСТЬ");
    add("TEZLANISH", "УСКОРЕНИЕ");
    add("PAS", "ПАС");
    add("DRIBLING", "ДРИБЛИНГ");
    add("ZARBA", "УДАР");
    add("HIMOYA", "ЗАЩИТА");
    add("CHIDAMLILIK", "ВЫНОСЛИВОСТЬ");
    add("KUCH", "СИЛА");
    add("DARVOZABON", "ВРАТАРЬ");
    add("YOPISH", "ЗАКРЫТЬ");
    add("ASOSIYGA", "В ОСНОВУ");
    add("SOTISH 90%", "ПРОДАТЬ 90%");
    add("XARID QILISH", "КУПИТЬ");
    add("Uy jamoasi", "Ваш клуб");
    add("Raqib", "Соперник");
    add("UCHRASHUV VAQTI", "ДЛИТЕЛЬНОСТЬ");
    add("QIYINLIK", "СЛОЖНОСТЬ");
    add("Oson", "Легко");
    add("O'rtacha", "Средне");
    add("Qiyin", "Сложно");
    add("BOSHLASH", "НАЧАТЬ МАТЧ");
    add("SIZNING JAMOANGIZ", "ВАШ КЛУБ");
    add("RAQIB", "СОПЕРНИК");
    add("ALMASHTIRISH", "СМЕНИТЬ");
    add("Jamoa yoki liga bo'yicha qidirish", "Поиск клуба или лиги");
    add("Mos jamoa topilmadi. Qidiruvni o'zgartiring.", "Клубы не найдены. Измените запрос.");
    add("TARKIB", "СОСТАВ");
    add("Tarkib", "Состав");
    add("Zaxira", "Запас");
    add("Taktika", "Тактика");
    add("Orqaga", "Назад");
    add("Davom etish", "Продолжить");
    add("O'yinga", "К матчу");
    add("ZAXIRA", "ЗАПАС");
    add("Darvozabon", "Вратарь");
    add("Hujumchi", "Нападающий");
    add("Yarim himoyachi", "Полузащитник");
    add("Himoyachi", "Защитник");
    add("Hujum chuqurligi", "Глубина атаки");
    add("Himoya chuqurligi", "Глубина защиты");
    add("Hujum kengligi", "Ширина атаки");
    add("Himoya kengligi", "Ширина защиты");
    add("Yarim himoyaning hujumga qo'shilishi", "Подключение полузащиты");
    add("Yarim himoyaning oldinda qolishi", "Позиция полузащиты");
    add("Oldinga harakat", "Забегания вперёд");
    add("Ortga qaytish", "Возвращение назад");
    add("Hujumda to'p atrofida zichlik", "Плотность атаки");
    add("Himoyada to'p atrofida zichlik", "Плотность защиты");
    add("Hujumkor dribling", "Атакующий дриблинг");
    add("Markaz orqali dribling", "Дриблинг через центр");
    add("Qarshi hujum", "Контратаки");
    add("Yordam masofasi", "Дистанция поддержки");
    add("Hududiy bosim", "Прессинг");
    add("Jamoa uslubi", "Стиль команды");
    add("UCHRASHUV TAYYORLANMOQDA", "ЗАГРУЗКА МАТЧА");
    add("UFG FOOTBALL • UCHRASHUV KUNI", "UFG FOOTBALL · ДЕНЬ МАТЧА");
    add("O'TKAZISH", "ПРОПУСТИТЬ");
    add("UCHRASHUV YAKUNI", "МАТЧ ЗАВЕРШЁН");
    add("UCHRASHUVLAR TARIXI", "ИСТОРИЯ МАТЧЕЙ");
    add("Tanlash", "Выбрать");
    add("O'yin haqida", "Об игре");
    add("Chiqish", "Выход");
    add("Yuklanmoqda...", "Загрузка…");
    add("O'yin sozlamalari", "Настройки игры");
    add("Ovoz", "Звук");
    add("Til", "Язык");
    add("Uchrashuvni tugatish", "Завершить матч");
    add("Takroriy lavha", "Повтор");
    add("Kamera", "Камера");
    add("Libos va yoritish", "Форма и освещение");
    add("Sozlamalar", "Настройки");
    add("Standart vaziyatlar", "Стандарты");
    add("Yuqori", "Высокая");
    add("Muvozanatli", "Средняя");
    add("Yengil", "Низкая");
    add("KADRLAR TEZLIGI", "ЧАСТОТА КАДРОВ");
    add("GRAFIKA", "ГРАФИКА");
    add("Tanlov avtomatik saqlanadi.", "Настройки сохраняются автоматически.");
    add("OFSAYD", "ОФСАЙД");
    add("O'yindan tashqari holat", "Положение вне игры");
    add("JOYSTIK", "ДЖОЙСТИК");
    add("Barmoq ortidan yuradi. Qo'yish: to'xtash.",
        "Следует за пальцем. Отпустите, чтобы остановиться.");
    add("PAS / KESMA PAS", "ПАС / ВРАЗРЕЗ");
    add("Tegib qo'yish: pas. Tepaga/pastga: baland.", "Касание — пас. Свайп вверх/вниз — навес.");
    add("Yon tomonga surib ushlang. Qo'yish: tayyorlash.",
        "Удерживайте удар для набора силы. Отпустите — удар.");
    add("Tepaga: oshirish. Pastga: aylantirish.", "Вверх — закидушка. Вниз — подкрутка.");
    add("SPRINT", "РЫВОК");
    add("Yugurayotganda bosib turing.", "Удерживайте во время движения.");
    add("PRESS / TO'SISH", "ПРЕССИНГ / ОПЕКА");
    add("Ushlash: 1.75 m kuzatish. Yon: to'sish.",
        "Удержание — сопровождение. Свайп вбок — опека.");
    add("PODKAT", "ПОДКАТ");
    add("Tegish: sirpanib to'pni olish.", "Касание — подкат.");
    add("Tegish: faol futbolchini almashtirish.", "Касание — смена активного игрока.");
    add("To'p nazorati", "Владение мячом");
    add("Zarbalar", "Удары");
    add("Darvozaga zarbalar", "Удары в створ");
    add("Aniq paslar", "Точные пасы");
    add("Qoidabuzarlik", "Нарушения");
    add("Tushunarli", "Понятно");
    add("Sotishni tasdiqlang", "Подтвердите продажу");
    add("Xaridni tasdiqlang", "Подтвердите покупку");
    add("Sotish", "Продать");
    add("Xarid qilish", "Купить");
    add("Bekor qilish", "Отмена");
    add("Qaysi joyga qo'yamiz?", "Выберите позицию в составе");
    add("Futbolchi yoki pozitsiya", "Имя или позиция");
    add("Jamoa nomi", "Название клуба");
    add("Qidirish", "Поиск");
    add("Nom yoki qiymat", "Имя или значение");
    add("Saqlash", "Сохранить");
    add("Futbolchi sotildi. Tarkib va byudjet saqlandi.",
        "Игрок продан. Состав и бюджет сохранены.");
    add("Xarid saqlandi. Futbolchi zaxira tarkibiga qo'shildi.",
        "Игрок куплен и добавлен в запас. Карьера сохранена.");
    add("Asosiy tarkib saqlandi.", "Основной состав сохранён.");
    add("Joylashuv mos emas yoki saqlash amalga oshmadi.",
        "Позиция не подходит или сохранение не удалось.");
    add("Ikkita turli jamoani tanlang.", "Выберите два разных клуба.");
    add("O'z jamoangiz va raqib uchun turli klublarni tanlang.", "Выберите два разных клуба.");
    add("Avval karyera yarating yoki davom ettiring.", "Сначала создайте или загрузите карьеру.");
  }
  private static void add(String a, String b) {
    LABELS.put(a, b);
  }
  static String text(String value) {
    if (value == null)
      return "";
    String exact = LABELS.get(value);
    if (exact != null)
      return exact;
    return value.replaceAll("Season (\\d+) \\(Week (\\d+)\\)", "Сезон $1 · неделя $2")
        .replaceAll("(\\d+)-mavsum \\((\\d+)-hafta\\)", "Сезон $1 · неделя $2")
        .replace("Manager: Owner/GM", "Роль: владелец клуба")
        .replace("Manager: Coach", "Роль: тренер")
        .replace("Manager: Player", "Роль: футболист")
        .replace("Vazifa: Klub egasi", "Роль: владелец клуба")
        .replace("Vazifa: Murabbiy", "Роль: тренер")
        .replace("Vazifa: Futbolchi", "Роль: футболист")
        .replace("Budget:", "Бюджет:")
        .replace("Byudjet:", "Бюджет:")
        .replace("Trust:", "Доверие:")
        .replace("Ishonch:", "Доверие:")
        .replace("Saved:", "Сохранено:")
        .replace("Saqlangan:", "Сохранено:")
        .replace("Maosh:", "Зарплата:")
        .replace(" / hafta", " / нед.")
        .replace("Asosiy tarkib:", "Основной состав:")
        .replace("ASOSIY ", "ОСНОВА ")
        .replace(" yosh", " лет")
        .replace(" daqiqa", " мин")
        .replace(" mln", " млн")
        .replace(" ming", " тыс.")
        .replace("TEZ ", "СКР ")
        .replace("   PAS ", "   ПАС ")
        .replace("   ZAR ", "   УДР ")
        .replace("Sotish: ", "Продажа: ")
        .replace("Narx: ", "Цена: ")
        .replace("Haftalik maosh: ", "Зарплата в неделю: ")
        .replace("Faqat zaxiradan sotiladi. Tarkibda kamida 14 futbolchi qoladi.",
            "Продажа из запаса. В клубе должно остаться не менее 14 игроков.")
        .replace("Tarkib va byudjet karyeraga saqlanadi.", "Состав и бюджет сохраняются в карьере.")
        .replace("Yarim himoya", "Полузащита")
        .replace("Himoya", "Защита")
        .replace("Hujum", "Атака")
        .replace("Darvozabon", "Вратарь");
  }
}
