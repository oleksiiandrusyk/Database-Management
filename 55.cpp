
#include <iostream>
#include <string>
#include <limits>
#include <sqlite3.h>
#include <clocale>

using namespace std;

sqlite3* базаДаних = nullptr;

// Отримання тексту від користувача
string отриматиТекст(const string& повідомлення)
{
    string значення;
    cout << повідомлення;
    getline(cin, значення);
    return значення;
}

// Виконання SQL-команди
bool виконатиКоманду(const string& запит)
{
    char* помилка = nullptr;

    int результат = sqlite3_exec(
        базаДаних,
        запит.c_str(),
        nullptr,
        nullptr,
        &помилка
    );

    if (результат != SQLITE_OK)
    {
        cout << "Помилка: " << помилка << endl;
        sqlite3_free(помилка);
        return false;
    }

    return true;
}

// Підготовка SQL-запиту
sqlite3_stmt* підготуватиЗапит(const string& запит)
{
    sqlite3_stmt* команда = nullptr;

    if (sqlite3_prepare_v2(
        базаДаних,
        запит.c_str(),
        -1,
        &команда,
        nullptr
    ) != SQLITE_OK)
    {
        cout << "Помилка підготовки запиту: "
             << sqlite3_errmsg(базаДаних) << endl;
        return nullptr;
    }

    return команда;
}

// Показ результатів SQL-запиту
void показатиЗапит(const string& запит)
{
    sqlite3_stmt* команда = підготуватиЗапит(запит);

    if (команда == nullptr)
        return;

    int кількістьПолів = sqlite3_column_count(команда);

    for (int i = 0; i < кількістьПолів; i++)
        cout << sqlite3_column_name(команда, i) << "\t";

    cout << endl;

    bool знайдено = false;

    while (sqlite3_step(команда) == SQLITE_ROW)
    {
        знайдено = true;

        for (int i = 0; i < кількістьПолів; i++)
        {
            const unsigned char* значення =
                sqlite3_column_text(команда, i);

            cout << (значення ?
                reinterpret_cast<const char*>(значення) : "NULL")
                << "\t";
        }

        cout << endl;
    }

    if (!знайдено)
        cout << "Записів не знайдено." << endl;

    sqlite3_finalize(команда);
}

// Створення таблиць бази даних
void створитиТаблиці()
{
    виконатиКоманду("PRAGMA foreign_keys = ON;");

    string запит = R"(
        CREATE TABLE IF NOT EXISTS "Касети" (
            "Код_Касети" TEXT PRIMARY KEY,
            "Назва" TEXT NOT NULL,
            "Тип_Касети" TEXT,
            "Ціна" REAL,
            "Примітки" TEXT
        );

        CREATE TABLE IF NOT EXISTS "Клієнт" (
            "Код_Клієнта" TEXT PRIMARY KEY,
            "ПІБ" TEXT NOT NULL
        );

        CREATE TABLE IF NOT EXISTS "Пункт_Прокату" (
            "Код_Запису" INTEGER PRIMARY KEY AUTOINCREMENT,
            "Дата_Видачі" TEXT,
            "Дата_Прийому" TEXT,
            "Кількість_Копій" INTEGER,
            "Дата_Повернення" TEXT,
            "Відмітка_Повернення" TEXT DEFAULT 'Ні',
            "Код_Касети" TEXT,
            "Код_Клієнта" TEXT,
            FOREIGN KEY ("Код_Касети")
                REFERENCES "Касети"("Код_Касети"),
            FOREIGN KEY ("Код_Клієнта")
                REFERENCES "Клієнт"("Код_Клієнта")
        );
    )";

    if (виконатиКоманду(запит))
        cout << "Структуру бази даних створено." << endl;
}

// Додавання касети
void додатиКасету()
{
    string код = отриматиТекст("Введіть код касети: ");
    string назва = отриматиТекст("Введіть назву касети: ");
    string тип = отриматиТекст("Введіть тип касети: ");
    string ціна = отриматиТекст("Введіть ціну: ");
    string примітки = отриматиТекст("Введіть примітки: ");

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(INSERT INTO "Касети"
        ("Код_Касети", "Назва", "Тип_Касети", "Ціна", "Примітки")
        VALUES (?, ?, ?, ?, ?);)"
    );

    if (команда == nullptr)
        return;

    sqlite3_bind_text(команда, 1, код.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(команда, 2, назва.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(команда, 3, тип.c_str(), -1, SQLITE_TRANSIENT);

    try
    {
        sqlite3_bind_double(команда, 4, stod(ціна));
    }
    catch (...)
    {
        cout << "Некоректне значення ціни." << endl;
        sqlite3_finalize(команда);
        return;
    }

    sqlite3_bind_text(
        команда, 5, примітки.c_str(), -1, SQLITE_TRANSIENT
    );

    if (sqlite3_step(команда) == SQLITE_DONE)
        cout << "Касету успішно додано." << endl;
    else
        cout << "Не вдалося додати касету: "
             << sqlite3_errmsg(базаДаних) << endl;

    sqlite3_finalize(команда);
}

// Додавання клієнта
void додатиКлієнта()
{
    string код = отриматиТекст("Введіть код клієнта: ");
    string піб = отриматиТекст("Введіть ПІБ клієнта: ");

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(INSERT INTO "Клієнт" ("Код_Клієнта", "ПІБ")
        VALUES (?, ?);)"
    );

    if (команда == nullptr)
        return;

    sqlite3_bind_text(команда, 1, код.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(команда, 2, піб.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(команда) == SQLITE_DONE)
        cout << "Клієнта успішно додано." << endl;
    else
        cout << "Не вдалося додати клієнта: "
             << sqlite3_errmsg(базаДаних) << endl;

    sqlite3_finalize(команда);
}

// Додавання запису про прокат
void додатиПрокат()
{
    string датаВидачі = отриматиТекст(
        "Дата видачі (РРРР-ММ-ДД): "
    );

    string датаПрийому = отриматиТекст(
        "Дата прийому (РРРР-ММ-ДД): "
    );

    string кількість = отриматиТекст("Кількість копій: ");
    string кодКасети = отриматиТекст("Код касети: ");
    string кодКлієнта = отриматиТекст("Код клієнта: ");

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(INSERT INTO "Пункт_Прокату"
        ("Дата_Видачі", "Дата_Прийому", "Кількість_Копій",
         "Код_Касети", "Код_Клієнта")
        VALUES (?, ?, ?, ?, ?);)"
    );

    if (команда == nullptr)
        return;

    sqlite3_bind_text(
        команда, 1, датаВидачі.c_str(), -1, SQLITE_TRANSIENT
    );

    sqlite3_bind_text(
        команда, 2, датаПрийому.c_str(), -1, SQLITE_TRANSIENT
    );

    try
    {
        int кількістьКопій = stoi(кількість);

        if (кількістьКопій <= 0)
        {
            cout << "Кількість копій має бути більшою за нуль." << endl;
            sqlite3_finalize(команда);
            return;
        }

        sqlite3_bind_int(команда, 3, кількістьКопій);
    }
    catch (...)
    {
        cout << "Некоректна кількість копій." << endl;
        sqlite3_finalize(команда);
        return;
    }

    sqlite3_bind_text(
        команда, 4, кодКасети.c_str(), -1, SQLITE_TRANSIENT
    );

    sqlite3_bind_text(
        команда, 5, кодКлієнта.c_str(), -1, SQLITE_TRANSIENT
    );

    if (sqlite3_step(команда) == SQLITE_DONE)
        cout << "Запис про прокат успішно додано." << endl;
    else
        cout << "Не вдалося додати запис. Перевірте коди касети та клієнта."
             << endl;

    sqlite3_finalize(команда);
}

// Перегляд усіх касет
void показатиКасети()
{
    cout << "\nСПИСОК КАСЕТ\n";

    показатиЗапит(
        R"(SELECT * FROM "Касети";)"
    );
}

// Перегляд клієнтів
void показатиКлієнтів()
{
    cout << "\nСПИСОК КЛІЄНТІВ\n";

    показатиЗапит(
        R"(SELECT * FROM "Клієнт";)"
    );
}

// Редагування касети
void редагуватиКасету()
{
    string код = отриматиТекст(
        "Введіть код касети для редагування: "
    );

    string назва = отриматиТекст("Нова назва: ");
    string ціна = отриматиТекст("Нова ціна: ");

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(UPDATE "Касети"
        SET "Назва" = ?, "Ціна" = ?
        WHERE "Код_Касети" = ?;)"
    );

    if (команда == nullptr)
        return;

    sqlite3_bind_text(
        команда, 1, назва.c_str(), -1, SQLITE_TRANSIENT
    );

    try
    {
        sqlite3_bind_double(команда, 2, stod(ціна));
    }
    catch (...)
    {
        cout << "Некоректне значення ціни." << endl;
        sqlite3_finalize(команда);
        return;
    }

    sqlite3_bind_text(
        команда, 3, код.c_str(), -1, SQLITE_TRANSIENT
    );

    if (sqlite3_step(команда) == SQLITE_DONE)
    {
        if (sqlite3_changes(базаДаних) > 0)
            cout << "Дані касети оновлено." << endl;
        else
            cout << "Касету з таким кодом не знайдено." << endl;
    }

    sqlite3_finalize(команда);
}

// Видалення касети
void видалитиКасету()
{
    string код = отриматиТекст(
        "Введіть код касети для видалення: "
    );

    string підтвердження = отриматиТекст(
        "Підтвердити видалення? (так/ні): "
    );

    if (підтвердження != "так")
    {
        cout << "Видалення скасовано." << endl;
        return;
    }

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(DELETE FROM "Касети"
        WHERE "Код_Касети" = ?;)"
    );

    if (команда == nullptr)
        return;

    sqlite3_bind_text(
        команда, 1, код.c_str(), -1, SQLITE_TRANSIENT
    );

    if (sqlite3_step(команда) == SQLITE_DONE)
    {
        if (sqlite3_changes(базаДаних) > 0)
            cout << "Касету видалено." << endl;
        else
            cout << "Касету не знайдено." << endl;
    }
    else
    {
        cout << "Не вдалося видалити касету. Можливо, вона "
             << "використовується в записах прокату." << endl;
    }

    sqlite3_finalize(команда);
}

// Сортування касет
void сортуватиКасети()
{
    cout << "\n1. За назвою\n";
    cout << "2. За ціною за зростанням\n";
    cout << "3. За ціною за спаданням\n";

    string вибір = отриматиТекст(
        "Оберіть спосіб сортування: "
    );

    if (вибір == "1")
    {
        показатиЗапит(
            R"(SELECT * FROM "Касети" ORDER BY "Назва" ASC;)"
        );
    }
    else if (вибір == "2")
    {
        показатиЗапит(
            R"(SELECT * FROM "Касети" ORDER BY "Ціна" ASC;)"
        );
    }
    else if (вибір == "3")
    {
        показатиЗапит(
            R"(SELECT * FROM "Касети" ORDER BY "Ціна" DESC;)"
        );
    }
    else
    {
        cout << "Невірний вибір." << endl;
    }
}

// Фільтрація записів прокату
void фільтруватиПрокат()
{
    string кількість = отриматиТекст(
        "Показати прокат із кількістю копій більше ніж: "
    );

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(SELECT
            "Код_Запису",
            "Дата_Видачі",
            "Дата_Прийому",
            "Кількість_Копій",
            "Дата_Повернення",
            "Відмітка_Повернення",
            "Код_Касети",
            "Код_Клієнта"
        FROM "Пункт_Прокату"
        WHERE "Кількість_Копій" > ?;)"
    );

    if (команда == nullptr)
        return;

    try
    {
        sqlite3_bind_int(команда, 1, stoi(кількість));
    }
    catch (...)
    {
        cout << "Некоректне значення кількості." << endl;
        sqlite3_finalize(команда);
        return;
    }

    cout << "\nРЕЗУЛЬТАТ ФІЛЬТРАЦІЇ\n";

    int кількістьПолів = sqlite3_column_count(команда);

    for (int i = 0; i < кількістьПолів; i++)
        cout << sqlite3_column_name(команда, i) << "\t";

    cout << endl;

    bool знайдено = false;

    while (sqlite3_step(команда) == SQLITE_ROW)
    {
        знайдено = true;

        for (int i = 0; i < кількістьПолів; i++)
        {
            const unsigned char* значення =
                sqlite3_column_text(команда, i);

            cout << (значення ?
                reinterpret_cast<const char*>(значення) : "NULL")
                << "\t";
        }

        cout << endl;
    }

    if (!знайдено)
        cout << "Записів за заданою умовою не знайдено." << endl;

    sqlite3_finalize(команда);
}

// Пошук клієнта за ПІБ
void знайтиКлієнта()
{
    string піб = отриматиТекст(
        "Введіть частину ПІБ для пошуку: "
    );

    sqlite3_stmt* команда = підготуватиЗапит(
        R"(SELECT * FROM "Клієнт" WHERE "ПІБ" LIKE ?;)"
    );

    if (команда == nullptr)
        return;

    string шаблон = "%" + піб + "%";

    sqlite3_bind_text(
        команда, 1, шаблон.c_str(), -1, SQLITE_TRANSIENT
    );

    cout << "\nРЕЗУЛЬТАТ ПОШУКУ\n";

    int кількістьПолів = sqlite3_column_count(команда);

    for (int i = 0; i < кількістьПолів; i++)
        cout << sqlite3_column_name(команда, i) << "\t";

    cout << endl;

    bool знайдено = false;

    while (sqlite3_step(команда) == SQLITE_ROW)
    {
        знайдено = true;

        for (int i = 0; i < кількістьПолів; i++)
        {
            const unsigned char* значення =
                sqlite3_column_text(команда, i);

            cout << (значення ?
                reinterpret_cast<const char*>(значення) : "NULL")
                << "\t";
        }

        cout << endl;
    }

    if (!знайдено)
        cout << "Клієнтів не знайдено." << endl;

    sqlite3_finalize(команда);
}

// Перегляд прокату з назвами касет, клієнтами та обчисленою сумою
void показатиПрокат()
{
    cout << "\nІНФОРМАЦІЯ ПРО ПРОКАТ\n";

    string запит = R"(
        SELECT
            П."Код_Запису" AS "Код запису",
            П."Дата_Видачі" AS "Дата видачі",
            К."Назва" AS "Назва касети",
            Кл."ПІБ" AS "ПІБ клієнта",
            П."Кількість_Копій" AS "Кількість копій",
            К."Ціна" AS "Ціна",
            П."Кількість_Копій" * К."Ціна" AS "Сума"
        FROM "Пункт_Прокату" П
        JOIN "Касети" К
            ON П."Код_Касети" = К."Код_Касети"
        JOIN "Клієнт" Кл
            ON П."Код_Клієнта" = Кл."Код_Клієнта";
    )";

    показатиЗапит(запит);
}

// Статистика прокату
void статистикаПрокату()
{
    cout << "\nСТАТИСТИКА ПРОКАТУ ЗА КАСЕТАМИ\n";

    string запит = R"(
        SELECT
            "Код_Касети" AS "Код касети",
            COUNT(*) AS "Кількість записів",
            MAX("Кількість_Копій") AS "Максимум копій",
            SUM("Кількість_Копій") AS "Усього копій"
        FROM "Пункт_Прокату"
        GROUP BY "Код_Касети";
    )";

    показатиЗапит(запит);
}

// Головне меню програми
void показатиМеню()
{
    cout << "\n====================================\n";
    cout << "       УПРАВЛІННЯ БАЗОЮ ДАНИХ\n";
    cout << "====================================\n";
    cout << "1. Додати касету\n";
    cout << "2. Додати клієнта\n";
    cout << "3. Додати запис про прокат\n";
    cout << "4. Переглянути касети\n";
    cout << "5. Переглянути клієнтів\n";
    cout << "6. Редагувати касету\n";
    cout << "7. Видалити касету\n";
    cout << "8. Сортувати касети\n";
    cout << "9. Фільтрувати записи прокату\n";
    cout << "10. Знайти клієнта\n";
    cout << "11. Переглянути прокат та обчислену суму\n";
    cout << "12. Переглянути статистику прокату\n";
    cout << "0. Завершити роботу\n";
    cout << "====================================\n";
}

int main()
{
    setlocale(LC_ALL, "");

    if (sqlite3_open("baza_ukr.db", &базаДаних) != SQLITE_OK)
    {
        cout << "Не вдалося відкрити базу даних." << endl;
        return 1;
    }

    cout << "Підключення до бази даних успішне." << endl;

    створитиТаблиці();

    int вибір;

    do
    {
        показатиМеню();

        cout << "Ваш вибір: ";

        if (!(cin >> вибір))
        {
            cin.clear();
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            cout << "Введіть номер пункту меню." << endl;
            continue;
        }

        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        switch (вибір)
        {
            case 1:
                додатиКасету();
                break;

            case 2:
                додатиКлієнта();
                break;

            case 3:
                додатиПрокат();
                break;

            case 4:
                показатиКасети();
                break;

            case 5:
                показатиКлієнтів();
                break;

            case 6:
                редагуватиКасету();
                break;

            case 7:
                видалитиКасету();
                break;

            case 8:
                сортуватиКасети();
                break;

            case 9:
                фільтруватиПрокат();
                break;

            case 10:
                знайтиКлієнта();
                break;

            case 11:
                показатиПрокат();
                break;

            case 12:
                статистикаПрокату();
                break;

            case 0:
                cout << "Роботу програми завершено." << endl;
                break;

            default:
                cout << "Такого пункту меню немає." << endl;
        }

    } while (вибір != 0);

    sqlite3_close(базаДаних);

    return 0;
}
