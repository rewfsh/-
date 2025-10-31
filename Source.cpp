#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <iostream>
#include <string>
#include <deque>
#include <fstream>
#include <random>
#include <locale>
#include <codecvt>
#include <map>
#include <vector>
#include <algorithm> 
#include <chrono>       // обязательно
#include <thread>       // для sleep_for

using namespace std::chrono_literals; 


const unsigned int WINDOW_WIDTH = 1280;
const unsigned int WINDOW_HEIGHT = 720;
const float SCALE_X = static_cast<float>(WINDOW_WIDTH) / 1920.f;
const float SCALE_Y = static_cast<float>(WINDOW_HEIGHT) / 1080.f;

// для std::shuffle
#include <ctime>     // для time()
#include <windows.h>

using namespace sf;
using namespace std;

bool  gMuted = false;     // текущее состояние
const float gFull = 100.f;     // обычная громкость

inline void ApplyGlobalVol() { Listener::setGlobalVolume(gMuted ? 0.f : gFull); }
inline void ToggleSound() { gMuted = !gMuted; ApplyGlobalVol(); }

// Предварительное объявление класса GameDay
class GameDay;

// Прототипы функций
void runPuzzleGame(RenderWindow& hostWindow, GameDay& gameDay);
void showIntro(RenderWindow& window);
void showGameIntro(RenderWindow& window);
void ShowAbout(RenderWindow& window, bool& returnToMenu);
void miniGame(RenderWindow& window, GameDay& gameDay);
void menu(RenderWindow& window);
void mainGame(RenderWindow& window, GameDay& gameDay);
void runMeteorGame(RenderWindow& window, GameDay& gameDay);
void runCodeGame(RenderWindow& window, GameDay& gameDay);
void runWireGame(RenderWindow& hostWindow, GameDay& gameDay);

// Класс для меню взаимодействия с персонажем
class InteractionMenu {
private:
    RectangleShape background;
    RectangleShape overlay;
    Text title;
    Text foodButton;
    Text waterButton;
    Font font;
    bool isVisible;

public:
    InteractionMenu() : isVisible(false) {
        if (!font.loadFromFile("NicoMoji-Regular.ttf")) {
        }

        // Настройка затемнения
        overlay.setFillColor(Color(0, 0, 0, 150));

        // Настройка фона меню
        background.setFillColor(Color(70, 70, 70));
        background.setOutlineThickness(2);
        background.setOutlineColor(Color::White);

        // Настройка заголовка
        title.setFont(font);
        title.setString("Choose action:");
        title.setCharacterSize(30);
        title.setFillColor(Color::White);

        // Настройка кнопок
        foodButton.setFont(font);
        foodButton.setString("Use Stew (+5 hunger)");
        foodButton.setCharacterSize(24);
        foodButton.setFillColor(Color::White);

        waterButton.setFont(font);
        waterButton.setString("Use Water (+5 thirst)");
        waterButton.setCharacterSize(24);
        waterButton.setFillColor(Color::White);
    }

    void show(Vector2f position, Vector2u windowSize) {
        isVisible = true;

        // Позиционируем элементы
        overlay.setSize(Vector2f(windowSize.x, windowSize.y));

        background.setSize(Vector2f(350 * SCALE_X, 200 * SCALE_Y));
        background.setPosition(position.x - 175 * SCALE_X, position.y - 100 * SCALE_Y);

        title.setPosition(position.x - title.getLocalBounds().width / 2, position.y - 80 * SCALE_Y);

        foodButton.setPosition(position.x - foodButton.getLocalBounds().width / 2, position.y - 20 * SCALE_Y);
        waterButton.setPosition(position.x - waterButton.getLocalBounds().width / 2, position.y + 20 * SCALE_Y);
    }

    void hide() {
        isVisible = false;
    }

    bool isOpen() const {
        return isVisible;
    }

    int handleClick(Vector2f mousePos) {
        if (!isVisible) return 0;

        if (foodButton.getGlobalBounds().contains(mousePos)) {
            return 1; // Выбрана еда
        }
        else if (waterButton.getGlobalBounds().contains(mousePos)) {
            return 2; // Выбрана вода
        }

        return 0; // Ничего не выбрано
    }

    void draw(RenderWindow& window) {
        if (!isVisible) return;

        window.draw(overlay);
        window.draw(background);
        window.draw(title);
        window.draw(foodButton);
        window.draw(waterButton);
    }
};

// Класс для управления ресурсами игрока
class PlayerResources {
private:
    int food;        // Количество тушенки
    int water;       // Количество воды
    int hunger;      // Уровень голода (0-10)
    int thirst;      // Уровень жажды (0-10)
    int energy;
    int alienTrust;
    Clock hungerClock;
    Clock thirstClock;

public:
    PlayerResources() : food(0), water(0), hunger(10), thirst(10), energy(10), alienTrust(0) {}

    void update() {
        if (hungerClock.getElapsedTime().asSeconds() > 30) {
            hunger -= rand() % 3;
            hungerClock.restart();
        }
        if (thirstClock.getElapsedTime().asSeconds() > 30) {
            thirst -= rand() % 3;
            thirstClock.restart();
        }

        hunger = max(0, min(10, hunger));
        thirst = max(0, min(10, thirst));
        energy = max(0, min(10, energy));
        food = max(0, food);
        water = max(0, water);
    }

    void addFood(int amount) { food += amount; }
    void addWater(int amount) { water += amount; }
    void addHunger(int amount) { hunger = max(0, min(10, hunger + amount)); }
    void addThirst(int amount) { thirst = max(0, min(10, thirst + amount)); }
    void addEnergy(int amount) { energy = max(0, min(10, energy + amount)); }
    void addAlienTrust(int amount) { alienTrust += amount; }

    int getFood() const { return food; }
    int getWater() const { return water; }
    int getHunger() const { return hunger; }
    int getThirst() const { return thirst; }
    int getEnergy() const { return energy; }
    int getAlienTrust() const { return alienTrust; }

    // Добавляем метод для получения максимального значения голода
    int getMaxHunger() const { return 10; }

    // Добавляем метод для получения максимального значения жажды
    int getMaxThirst() const { return 10; }
};

class ResourceIndicators {
private:
    // Индикаторы голода и жажды (полоски)
    RectangleShape hungerBar;
    RectangleShape hungerBarBackground;
    RectangleShape thirstBar;
    RectangleShape thirstBarBackground;

    // Текстовые метки
    Text hungerText;
    Text thirstText;
    Text foodCountText;
    Text waterCountText;
    Text energyText;
    Text trustText;
    Font font;

public:
    // В классе ResourceIndicators измените конструктор:

    ResourceIndicators() {
        if (!font.loadFromFile("NicoMoji-Regular.ttf")) {
            cerr << "Failed to load font" << endl;
        }

        // Настройка индикатора голода
        hungerBarBackground.setSize(Vector2f(200 * SCALE_X, 20 * SCALE_Y));
        hungerBarBackground.setFillColor(Color(50, 50, 50));
        hungerBarBackground.setPosition(50 * SCALE_X, 65 * SCALE_Y); // Было 50, теперь 60

        hungerBar.setSize(Vector2f(200 * SCALE_X, 20 * SCALE_Y));
        hungerBar.setFillColor(Color(85, 27, 27));
        hungerBar.setPosition(50 * SCALE_X, 65 * SCALE_Y); // Было 50, теперь 60

        hungerText.setFont(font);
        hungerText.setString("Hunger:");
        hungerText.setCharacterSize(16);
        hungerText.setPosition(50 * SCALE_X, 30 * SCALE_Y); // Было 30, теперь 40

        // Настройка индикатора жажды
        thirstBarBackground.setSize(Vector2f(200 * SCALE_X, 20 * SCALE_Y));
        thirstBarBackground.setFillColor(Color(50, 50, 50));
        thirstBarBackground.setPosition(50 * SCALE_X, 120 * SCALE_Y); // Было 100, теперь 110

        thirstBar.setSize(Vector2f(200 * SCALE_X, 20 * SCALE_Y));
        thirstBar.setFillColor(Color(27, 36, 85));
        thirstBar.setPosition(50 * SCALE_X, 120 * SCALE_Y); // Было 100, теперь 110

        thirstText.setFont(font);
        thirstText.setString("Thirst:");
        thirstText.setCharacterSize(16);
        thirstText.setPosition(50 * SCALE_X, 87 * SCALE_Y); // Было 80, теперь 90

        // Настройка счетчиков ресурсов
        foodCountText.setFont(font);
        foodCountText.setCharacterSize(16);
        foodCountText.setPosition(260 * SCALE_X, 55 * SCALE_Y); // Было 50, теперь 60

        waterCountText.setFont(font);
        waterCountText.setCharacterSize(16);
        waterCountText.setPosition(260 * SCALE_X, 115 * SCALE_Y); // Было 100, теперь 110

        energyText.setFont(font);
        energyText.setCharacterSize(16);
        energyText.setPosition(50 * SCALE_X, 160 * SCALE_Y); // Было 150, теперь 160

        trustText.setFont(font);
        trustText.setCharacterSize(16);
        trustText.setPosition(50 * SCALE_X, 190 * SCALE_Y); // Было 180, теперь 190
    }

    void update(const PlayerResources& resources) {
        // Обновляем индикаторы (10 единиц = полная полоса)
        hungerBar.setSize(Vector2f(resources.getHunger() * 20 * SCALE_X, 20 * SCALE_Y));
        thirstBar.setSize(Vector2f(resources.getThirst() * 20 * SCALE_X, 20 * SCALE_Y));

        // Обновляем счетчики ресурсов
        foodCountText.setString("Stew: " + to_string(resources.getFood()));
        waterCountText.setString("Water: " + to_string(resources.getWater()));

        energyText.setString("Energy: " + to_string(resources.getEnergy()));
        trustText.setString("Alien Trust: " + to_string(resources.getAlienTrust()));
    }

    void draw(RenderWindow& window) {
        // Рисуем индикаторы
        window.draw(hungerBarBackground);
        window.draw(hungerBar);
        window.draw(thirstBarBackground);
        window.draw(thirstBar);

        // Рисуем текст
        window.draw(hungerText);
        window.draw(thirstText);
        window.draw(foodCountText);
        window.draw(waterCountText);
        window.draw(energyText);
        window.draw(trustText);
    }
};

class GameDay {
private:
    int currentDay;
    PlayerResources resources;
    ResourceIndicators indicators;
    InteractionMenu interactionMenu;

    Texture backgroundTexture;
    Sprite background;
    Texture systemTexture;
    Sprite system;
    Texture sysBlockTexture;
    Sprite sysBlock;
    Texture exitSysTexture;
    Sprite exitSys;
    Texture nextDayTexture;
    Sprite nextDay;
    Texture playGameTexture;
    Sprite playGame;
    Texture characterTexture;
    Sprite character;
    int selectedButtonIndex = -1;
    string lastEventInit{};
    bool miniGamePlayed = false;
    bool endingDisplayed = false;
    bool endingFinished = false;

    deque<string> recentEventHistory; // История событий последних 15 дней
    const int NO_REPEAT_DAYS = 15;

    Text dayText;
    Text eventText;
    Text resultText;
    Font font;

    bool systemVisible;
    string currentEvent;
    vector<wstring> dayResults;
    wstring previousEventResult;
    wstring lastEventResult;

    RectangleShape textBackground;
    FloatRect textBounds;

    vector<RectangleShape> choiceButtons;
    vector<Text> choiceTexts;
    vector<wstring> choiceKeys;

    bool eventCompleted = false;

    struct DayInfo {
        wstring title;
        wstring description;
        map<string, wstring> dynamicDescriptions;
    };

    struct EventResult {
        wstring text;
        int food = 0;
        int water = 0;
        int energy = 0;
        int alienTrust = 0;
    };

    struct GameEvent {
        wstring description;
        EventResult winResult;
        EventResult loseResult;
    };

    struct TextEventChoice {
        wstring buttonText;
        wstring resultText;
        bool isPositive;
        int food = 0;
        int water = 0;
        int energy = 0;
        int alienTrust = 0;
    };

    struct TextEvent {
        wstring description;
        map<wstring, TextEventChoice> choices;
    };

    struct AlienEvent {
        wstring description;
        map<wstring, TextEventChoice> choices;
    };

    struct Ending {
        wstring title;
        wstring description;
    };

    map<int, DayInfo> days;
    map<string, GameEvent> minigames;
    map<string, TextEvent> textEvents;
    map<string, AlienEvent> alienEvents;
    map<string, Ending> endings;

    vector<string> recentEvents;

    wstring wrapText(const wstring& text, float maxWidth) {
        wstring result;
        wstring currentLine;
        Text tempText;
        tempText.setFont(font);
        tempText.setCharacterSize(28 * SCALE_X);

        for (wchar_t c : text) {
            currentLine += c;
            tempText.setString(currentLine);
            if (tempText.getLocalBounds().width > maxWidth) {
                if (!result.empty()) result += L'\n';
                result += currentLine.substr(0, currentLine.length() - 1);
                currentLine = currentLine.back();
            }
        }

        if (!currentLine.empty()) {
            if (!result.empty()) result += L'\n';
            result += currentLine;
        }

        return result;
    }

    void setupChoiceButtons(const TextEvent& event) {
        choiceButtons.clear();
        choiceTexts.clear();
        choiceKeys.clear();
        selectedButtonIndex = -1;

        float startX = textBackground.getPosition().x + 600 * SCALE_X;
        float startY = textBackground.getPosition().y + textBackground.getSize().y + 153 * SCALE_Y;
        float buttonWidth = 220.f * SCALE_X;
        float buttonHeight = 70.f * SCALE_Y;
        float buttonSpacing = 20.f * SCALE_X;

        for (const auto& choice : event.choices) {
            RectangleShape button(Vector2f(buttonWidth, buttonHeight));
            button.setFillColor(Color(194, 140, 93));
            button.setOutlineThickness(2);
            button.setOutlineColor(Color::White);
            button.setPosition(startX, startY);

            Text choiceText;
            choiceText.setFont(font);
            choiceText.setString(choice.second.buttonText);
            choiceText.setCharacterSize(18 * SCALE_X);
            choiceText.setFillColor(Color::White);

            FloatRect textRect = choiceText.getLocalBounds();
            choiceText.setOrigin(textRect.left + textRect.width / 2.0f,
                textRect.top + textRect.height / 2.0f);
            choiceText.setPosition(startX + buttonWidth / 2.0f,
                startY + buttonHeight / 2.0f);

            choiceButtons.push_back(button);
            choiceTexts.push_back(choiceText);
            choiceKeys.push_back(choice.first);

            startX += buttonWidth + buttonSpacing;
        }
    }

    void setupAlienChoiceButtons(const AlienEvent& event) {
        choiceButtons.clear();
        choiceTexts.clear();
        choiceKeys.clear();
        selectedButtonIndex = -1;

        float startX = textBackground.getPosition().x + 600 * SCALE_X;
        float startY = textBackground.getPosition().y + textBackground.getSize().y + 153 * SCALE_Y;
        float buttonWidth = 220.f * SCALE_X;
        float buttonHeight = 70.f * SCALE_Y;
        float buttonSpacing = 20.f * SCALE_X;

        for (const auto& choice : event.choices) {
            RectangleShape button(Vector2f(buttonWidth, buttonHeight));
            button.setFillColor(Color(194, 140, 93));
            button.setOutlineThickness(2);
            button.setOutlineColor(Color::White);
            button.setPosition(startX, startY);

            Text choiceText;
            choiceText.setFont(font);
            choiceText.setString(choice.second.buttonText);
            choiceText.setCharacterSize(18 * SCALE_X);
            choiceText.setFillColor(Color::White);

            FloatRect textRect = choiceText.getLocalBounds();
            choiceText.setOrigin(textRect.left + textRect.width / 2.0f,
                textRect.top + textRect.height / 2.0f);
            choiceText.setPosition(startX + buttonWidth / 2.0f,
                startY + buttonHeight / 2.0f);

            choiceButtons.push_back(button);
            choiceTexts.push_back(choiceText);
            choiceKeys.push_back(choice.first);

            startX += buttonWidth + buttonSpacing;
        }
    }

public:
    bool isEndingFinished() const { return endingFinished; }
    int getCurrentDay() const { return currentDay; }
    PlayerResources& getResources() { return resources; }
    bool isInteractionMenuOpen() const { return interactionMenu.isOpen(); }
    void hideInteractionMenu() { interactionMenu.hide(); }

    GameDay() : currentDay(1), systemVisible(false), lastEventResult(L"") {
        dayResults.resize(31);
        initializeGameData();
        previousEventResult = L"";

        if (!font.loadFromFile("arial.ttf")) {
            cerr << "Не удалось загрузить шрифт" << endl;
        }

        textBackground.setSize(Vector2f(1263 * SCALE_X, 203 * SCALE_Y));
        textBackground.setFillColor(Color::Transparent);
        textBackground.setPosition(250 * SCALE_X, 290 * SCALE_Y);

        dayText.setFont(font);
        dayText.setCharacterSize(35 * SCALE_X);
        dayText.setFillColor(Color(18, 16, 42));
        dayText.setPosition(480 * SCALE_X, 210 * SCALE_Y);

        eventText.setFont(font);
        eventText.setCharacterSize(25 * SCALE_X);
        eventText.setFillColor(Color(18, 16, 42));
        eventText.setPosition(textBackground.getPosition().x + 20 * SCALE_X, textBackground.getPosition().y + 25 * SCALE_Y);
        eventText.setLineSpacing(1.2f);

        resultText.setFont(font);
        resultText.setCharacterSize(25 * SCALE_X);
        resultText.setFillColor(Color(18, 16, 42));
        resultText.setPosition(textBackground.getPosition().x + 20 * SCALE_X, textBackground.getPosition().y + 340 * SCALE_Y);

        loadDayBackground();

        if (!sysBlockTexture.loadFromFile("IM/main/sisblock.png")) {
            cerr << "Не удалось загрузить текстуру системного блока" << endl;
        }
        sysBlock.setTexture(sysBlockTexture);
        sysBlock.setScale(SCALE_X, SCALE_Y);
        sysBlock.setPosition(890 * SCALE_X, 317 * SCALE_Y);

        if (!systemTexture.loadFromFile("IM/main/sistem.png")) {
            cerr << "Не удалось загрузить текстуру системы" << endl;
        }
        system.setTexture(systemTexture);
        system.setScale(SCALE_X, SCALE_Y);
        system.setPosition(0, 0);

        if (!exitSysTexture.loadFromFile("IM/main/exitsis.png")) {
            cerr << "Не удалось загрузить текстуру выхода из системы" << endl;
        }
        exitSys.setTexture(exitSysTexture);
        exitSys.setScale(SCALE_X, SCALE_Y);
        exitSys.setPosition(1489 * SCALE_X, 188 * SCALE_Y);

        if (!nextDayTexture.loadFromFile("IM/main/next.png")) {
            cerr << "Не удалось загрузить текстуру следующего дня" << endl;
        }
        nextDay.setTexture(nextDayTexture);
        nextDay.setScale(SCALE_X, SCALE_Y);
        nextDay.setPosition(1421 * SCALE_X, 374 * SCALE_Y);

        if (!playGameTexture.loadFromFile("IM/main/playg.png")) {
            cerr << "Не удалось загрузить текстуру игры" << endl;
        }
        playGame.setTexture(playGameTexture);
        playGame.setScale(SCALE_X, SCALE_Y);
        playGame.setPosition(1418 * SCALE_X, 550 * SCALE_Y);

        if (!characterTexture.loadFromFile("IM/main/pers.png")) {
            cerr << "Не удалось загрузить текстуру персонажа" << endl;
        }
        character.setTexture(characterTexture);
        character.setScale(SCALE_X, SCALE_Y);
        character.setPosition(1426 * SCALE_X, 490 * SCALE_Y);

        selectRandomEvent();
    }

    void initializeGameData() {
        days[1] = { L"День 1: Кровавый причал",
        L"Корабль 'Гефест-7' врезался в доки станции 'КАТЕР-3000' с оглушительным скрежетом. Аварийные огни мигают "
        L"в такт предсмертным конвульсиям системы. В разорванном шлюзе - три глубоких параллельных царапины, "
        L"свежие, будто сделаны минуту назад. Последняя запись в логах: 'Они сломали двери ангара... боже... "
        L"это не люди... код 9-7-0...'. В коридоре ведущем к медотсеку - лужи черной жидкости, которая "
        L"отступает от света вашего фонаря." };

        days[2] = { L"День 2: Стальные похороны",
                   L"Станция погружена в гробовую тишину, нарушаемую только ритмичными ударами по корпусу - будто "
                   L"гигантское сердце бьется где-то в глубинах. В диспенсере осталось 12 пакетов воды с плавающими "
                   L"черными частицами. На панели управления - высохшая рука с обломанными ногтями, зажатая в щели "
                   L"между панелями. Кровью на стене выведено: 'НЕ ИЩИТЕ ЭКИПАЖ. ОНИ УЖЕ НЕ ТЕ'." };

        days[3] = { L"День 3: Разодранная плоть",
                   L"Медотсек выглядит как бойня. Шкафы взломаны изнутри, на потолке - веер брызг запекшейся крови. "
                   L"В углу - окровавленный бинт с кривыми буквами: 'ОНИ В ВЕНТИЛЯЦИИ. НЕ ДЫШИТЕ ГЛУБОКО НОЧЬЮ'. "
                   L"Под койкой найдена детская кукла с вырванными глазами, ее голова повернута на 180 градусов. "
                   L"В разорванном животе - фотография вашей команды, где все лица стерты, кроме вашего." };

        days[4] = { L"День 4: Голоса в пустоте",
                   L"Радио ловит обрывки сигнала: '...не верьте своим глазам... они имитируют... код 9-7-0... "
                   L"повторяю, не спите...'. На мониторах камер - мелькающие тени, которые всегда оказываются "
                   L"в мертвых зонах. В коридоре B температура внезапно падает до -10°C. Ваше отражение в "
                   L"зеркале моргает с задержкой в две секунды." };

        days[5] = { L"День 5: Ползучая тьма",
                   L"Камеры 5-го сектора фиксируют движение каждые 47 минут - ровно в 3:47 утра. Датчики показывают "
                   L"пустоту. В коридоре B обнаружены борозды на полу - будто что-то массивное волочили в жилой "
                   L"блок. Стены покрыты липкой субстанцией, которая испаряется при приближении. В вашей каюте "
                   L"исчезли все зеркала." };

        days[6] = { L"День 6: Пиршество",
                   L"Столовая превращена в алтарь ужаса. На стене - отпечаток лапы с семью пальцами, каждый "
                   L"длиннее человеческой руки. В холодильнике - полупереваренная рука в обрывках вашей "
                   L"униформы. На запястье - ваши часы, стрелки застыли на 3:47. В микроволновке что-то "
                   L"громко стучит, хотя она отключена от питания." };

        days[7] = { L"День 7: Ложная реальность",
                   L"Компьютер бредит: 'СИСТЕМА ОТКЛЮЧЕНА. ОСТАЛОСЬ: 23 ДНЕЙ'. Датчики показывают норму, но "
                   L"вентиляция выдувает теплый воздух с запахом гниющего мяса. В зеркале медотсека на секунду "
                   L"отразилась фигура за вашей спиной - высокая, с конечностями, сломанными под "
                   L"невозможными углами. Она шепчет ваше имя, но звук идет из вашего рта." };

        days[8] = { L"День 8: Последний свидетель",
                   L"Найден дневник инженера с последней записью: 'Они проникают через вентиляцию. Не смотрите им "
                   L"в глаза - они узнают вас по зрачкам. Камера 13 - единственное безопасное место, там нет "
                   L"зеркал...' На обороте - детский рисунок: черная фигура с семью пальцами на каждой руке." };

        days[9] = { L"День 9: Персональный ад",
                   L"У двери лежит изувеченная крыса с биркой 'Для тебя'. В желудке - человеческий палец с вашим "
                   L"кольцом. На потолке над койкой появились капли свежей крови. Вентиляция периодически "
                   L"выдувает клочья волос, похожих на ваши." };

        days[10] = { L"День 10: Половина пути",
                    L"10 дней в этом аду. Станция оседает - где-то внизу провалилась палуба. По ночам "
                    L"в вентиляции слышны шаги и... чье-то мерное постукивание по металлу. Раз-два-три. Пауза. Повтор." };

        days[11] = { L"День 11: Чужие голоса",
                    L"Вентиляция дрожит - будто что-то массивное ползет к жилому сектору. В динамиках "
                    L"шепот на вашем языке: 'Мы скоро найдем тебя...'. Температура в каюте падает до 12°C. "
                    L"Ваше отражение в луже масла улыбается, когда вы этого не видите." };

        days[12] = { L"День 12: Охота",
                    L"Ночью что-то ломилось в дверь 3 часа. Утром нашли царапины глубиной в сантиметр. "
                    L"В туалете зеркало разбито изнутри. На осколках - отпечатки ладоней размером с тарелку. "
                    L"Вода в раковине имеет вкус крови." };

        days[13] = { L"День 13: Пленник",
                    L"Камера 'ОНО' пуста, но на стенах - следы когтей и брызги черной слизи. В углу "
                    L"дневник: 'Оно принимает наши лица. Джексон пытался застрелиться - пуля прошла навылет. "
                    L"Оно встало и засмеялось'. На последней странице - ваш портрет." };

        days[14] = { L"День 14: Двойник",
                    L"Труп в скафандре сидит у монитора. В шлеме - ваше лицо с жуткой ухмылкой. "
                    L"В нагрудном кармане фото: вы с семьей, но все лица стерты, кроме вашего. На обороте: "
                    L"'Ты следующий'. Ваши часы показывают 3:47, хотя сейчас день." };

        days[15] = { L"День 15: Растворение разума",
                    L"Стены дышат. Вода в стакане формирует узоры, складывающиеся в цифры 9-7-0. "
                    L"Ваше отражение теперь постоянно отстает на 5 секунд. Голоса в голове слились "
                    L"в хор, напевающий колыбельную на языке, который вы понимаете, но никогда не слышали. "
                    L"На руке появилась татуировка: 'ТЫ УЖЕ ОДИН ИЗ НИХ'." };

        days[16] = { L"День 16: Пробуждение",
                    L"Вы пришли в себя в медотсеке с тату 'НЕ СПИ' на руке. Последние 5 дней - провал. "
                    L"На груди - шрам в форме семипалой лапы. В камере хранения все двери изнутри покрыты царапинами. "
                    L"Ваш дневник заполнен записями не вашим почерком." };

        days[17] = { L"День 17: Последний сигнал",
                    L"Радио: '...корабль через 72 часа... код 9-7-0...'. Голос - точная копия вашего. "
                    L"В коридоре B найдена свежая лужа черной слизи. Она движется к вашей каюте. "
                    L"В зеркалах теперь видны только черные силуэты." };

        days[18] = { L"День 18: Жертвоприношение",
                    L"В центре станции вырос алтарь из обломков. Ваша фотография в черной рамке окружена "
                    L"12 зубами. На потолке висит... нет, лучше не смотреть. Вентиляция замолчала - что-то "
                    L"перекрыло airflow. Ночью кто-то гладил вас по волосам." };

        days[19] = { L"День 19: Последний свет",
                    L"Энергии 10%. Аварийное освещение мерцает. В темноте слышно шуршание - будто "
                    L"что-то большое ползет по стене. Генератор захлебывается. Скоро тьма. "
                    L"Ваше отражение больше не повторяет ваши движения." };

        days[20] = { L"День 20: Финал",
                    L"Спасательный челнок на подходе. До шлюза 200 метров по темному коридору. "
                    L"За спиной слышно тяжелое дыхание и... щелканье когтей по металлу. Бегите." };

        days[21] = { L"День 21: Чёрный пульс",
                    L"Станция вышла на орбиту вокруг пульсирующей черной сферы. Свет искривляется, "
                    L"образуя гало из мертвых лиц. Компьютер регистрирует тысячи новых жизненных форм "
                    L"на борту. В темных углах стенки шевелятся, как если бы что-то огромное "
                    L"двигалось прямо сквозь металл." };

        days[22] = { L"День 22: Зеркальный кошмар",
                    L"Вы столкнулись лицом к лицу... с собой. Ваш двойник стоял в конце коридора, "
                    L"его рот растянут в неестественной улыбке. Когда вы побежали к нему, существо "
                    L"растворилось, оставив лужу черной слизи с вашими отпечатками. Теперь вы "
                    L"периодически видите его краем глаза - он всегда повернут к вам спиной." };

        days[23] = { L"День 23: Священный голод",
                    L"Припасы закончились. Последняя банка тушенки содержала человеческий зуб с "
                    L"вашей меткой. Вода в диспенсере теперь густая и теплая, пахнет медью. "
                    L"Вы поймали себя на мысли, что слышите шаги... изнутри своих собственных легких." };

        days[24] = { L"День 24: Колыбельная тьмы",
                    L"Радио транслирует детский голос, поющий на забытом языке. В середине "
                    L"трансляции раздается ваш собственный смех: 'Скоро мы будем вместе навсегда'. "
                    L"На потолке каюты проступили капли крови, складывающиеся в координаты "
                    L"шлюза - именно там, где вы нашли первый труп." };

        days[25] = { L"День 25: Живая станция",
                    L"Сектор C теперь в два раза больше. Новые коридоры покрыты пульсирующими "
                    L"жилами. Температура достигает 40°C. В центре - комната с алтарем из "
                    L"костей и проводов. На нем лежит дневник с вашей фотографией на последней "
                    L"странице. Датирован он... завтрашним числом." };

        days[26] = { L"День 26: Танцующие тени",
                    L"Тени больше не подчиняются законам физики. Они сливаются в гигантские "
                    L"многоногие силуэты. Ваша собственная тень иногда остается на месте, "
                    L"когда вы уходите. В зеркалах теперь видны только они - черные фигуры, "
                    L"которые машут вам, когда вы отворачиваетесь." };

        days[27] = { L"День 27: Кровь станции",
                    L"Стыки панелей сочатся теплой жидкостью. Компьютер показывает 10,000+ "
                    L"жизненных форм. В медотсеке вы увидели, как ваше отражение повернулось "
                    L"и ушло. Теперь, когда вы спите (если вам это удается), кто-то шепчет "
                    L"вам на ухо координаты места, которого нет на картах." };

        days[28] = { L"День 28: Последний алтарь",
                    L"Центральный зал превращен в храм. Алтарь сложен из костей и проводов, "
                    L"увенчан вашей фотографией в черной рамке. 12 зубов образуют круг. "
                    L"Потолок усеян... нет, лучше не смотреть. Вентиляция замолчала - что-то "
                    L"большое перекрыло airflow. Ночью вы проснулись от того, что кто-то "
                    L"гладил вас по волосам." };

        days[29] = { L"День 29: Великое пробуждение",
                    L"Вы очнулись в незнакомом помещении. Ваше тело покрыто резными символами, "
                    L"которые кровоточат, но не болят. В углу сидит... вы. Существо поднимает "
                    L"голову, его рот растягивается до ушей: 'Скоро мы станем целым'. "
                    L"Зеркала теперь показывают только тьму с парящими в ней красными точками." };

        days[30] = { L"День 30: Вечное слияние",
                    L"Станция дышит. Металл стал мягким, теплым, почти живым. Ваша кожа "
                    L"покрывается черными прожилками, которые не болят, а ласкают. В голове "
                    L"хор голосов поет вашу любимую колыбельную. Спасательный корабль "
                    L"на подходе, но вы больше не хотите уходить. Вы наконец-то поняли - "
                    L"они были здесь всегда. И вы тоже." };

        minigames["1_1"] = {
            L"Искры в щитке! Переподключите провода за 20 секунд.",
            { L"Энергия восстановлена!\n +2 к энергии.", 0, 0, 2, 0 },
            { L"Короткое замыкание.\n -1 день работы генератора.", 0, 0, -1, 0 }
        };

        minigames["1_2"] = {
            L"Метеоритный дождь! Уклоняйтесь, чтобы не получить пробоину.",
            { L"Корабль цел. \nНашли редкий металл (+1 доверия).", 0, 0, 0, 1 },
            { L"Пробоина в секторе 3. \nПотеряны 2 еды и 1 вода.", -2, -1, 0, 0 }
        };

        minigames["1_3"] = {
            L"Введите код пришельцев (формат: Х-Х-Х):",
            { L"Они довольны! Доверие +5.\n Подарили устройство для воды.", 0, 1, 0, 5 },
            { L"Корабль атакован! -3 еды,\n доверие = 1.", -3, 0, 0, 1 }
        };
        minigames["1_4"] = {
             L"Система навигации повреждена! Соберите карту из фрагментов.",
            { L"Навигация восстановлена! +2 к энергии.", 0, 0, 2, 0 },
            { L"Не удалось восстановить систему.\n -1 день работы генератора.", 0, 0, -1, 0 }
        };


        textEvents["2_1"] = {
            L"В продовольственном складе завелись паразиты!",
            {
                { L"Уничтожить паразитов",
                    {
                        L"Уничтожить паразитов",
                        L"Вы потратили энергию,\n но спасли запасы еды.",
                        true,
                        0, 0, -1, 0
                    }
                },
                { L"Игнорировать",
                    {
                        L"Игнорировать",
                        L"Паразиты испортили часть ваших запасов.",
                        false,
                        -2, 0, 0, 0
                    }
                }
            }
        };

        textEvents["2_2"] = {
            L"Система очистки воды дает сбой!",
            {
                { L"Починить немедленно",
                    {
                        L"Починить немедленно",
                        L"Вы восстановили систему, но сильно устали.",
                        true,
                        0, 3, -2, 0
                    }
                },
                { L"Отложить ремонт",
                    {
                        L"Отложить ремонт",
                        L"Вода стала мутной, её стало меньше.",
                        false,
                        0, -2, 0, 0
                    }
                }
            }
        };

        textEvents["2_3"] = {
            L"Обнаружен заброшенный исследовательский модуль.",
            {
                { L"Исследовать",
                    {
                        L"Исследовать",
                        L"Вы нашли полезные припасы и схемы!",
                        true,
                        2, 1, -1, 0
                    }
                },
                { L"Не рисковать",
                    {
                        L"Не рисковать",
                        L"Модуль остался нетронутым... \nа вдруг там что-то ценное?",
                        false,
                        0, 0, 0, 0
                    }
                }
            }
        };

        textEvents["2_4"] = {
            L"Пойман странный радиосигнал неизвестного происхождения.",
            {
                { L"Ответить на сигнал",
                    {
                        L"Ответить на сигнал",
                        L"Это оказались дружественные исследователи! \nОни делятся ресурсами.",
                        true,
                        1, 1, 0, 0
                    }
                },
                { L"Проигнорировать",
                    {
                        L"Проигнорировать",
                        L"Сигнал прекратился.\n Возможно, вы что-то упустили...",
                        false,
                        0, 0, 0, 0
                    }
                }
            }
        };

        textEvents["2_5"] = {
            L"Встретили группу других выживших. Они просят еду.",
            {
                { L"Поделиться запасами",
                    {
                        L"Поделиться запасами",
                        L"Они благодарны и дают вам фильтры для воды.",
                        true,
                        -1, 3, 0, 0
                    }
                },
                { L"Отказать",
                    {
                        L"Отказать",
                        L"Они ушли, но теперь вы \nчувствуете себя небезопасно.",
                        false,
                        0, 0, -1, 0
                    }
                }
            }
        };

        textEvents["2_6"] = {
            L"Нашли поврежденный генератор. Попытаться починить?",
            {
                { L"Попытаться починить",
                    {
                        L"Попытаться починить",
                        L"Вы восстановили часть энергосистемы!",
                        true,
                        0, 0, 2, 0
                    }
                },
                { L"Оставить как есть",
                    {
                        L"Оставить как есть",
                        L"Генератор окончательно сломался\n на следующий день.",
                        false,
                        0, 0, -1, 0
                    }
                }
            }
        };

        textEvents["2_7"] = {
            L"Обнаружен зараженный склад с припасами.",
            {
                { L"Взять припасы",
                    {
                        L"Взять припасы",
                        L"Вы нашли еду, но контакт с\n заражением отнял силы.",
                        true,
                        2, 0, -2, 0
                    }
                },
                { L"Не трогать",
                    {
                        L"Не трогать",
                        L"Вы избежали заражения,\n но остались без припасов.",
                        false,
                        0, 0, 0, 0
                    }
                }
            }
        };

        textEvents["2_8"] = {
            L"Система вентиляции заполняется токсичным газом!",
            {
                { L"Починить систему",
                    {
                        L"Починить систему",
                        L"Вы устранили утечку, \nно вдыхали ядовитый газ.",
                        true,
                        0, 0, -3, 0
                    }
                },
                { L"Эвакуироваться",
                    {
                        L"Эвакуироваться",
                        L"Вы потеряли доступ к части станции,\n но сохранили здоровье.",
                        false,
                        -1, -1, 0, 0
                    }
                }
            }
        };

        textEvents["2_9"] = {
            L"Нашли странное устройство с мигающими огнями.",
            {
                { L"Активировать",
                    {
                        L"Активировать",
                        L"Устройство оказалось очистителем воды!",
                        true,
                        0, 3, -1, 0
                    }
                },
                { L"Разобрать на части",
                    {
                        L"Разобрать на части",
                        L"Вы получили материалы,\n но устройство уничтожено.",
                        false,
                        1, 0, 0, 0
                    }
                }
            }
        };

        textEvents["2_10"] = {
            L"Ваш лагерь атакован неизвестными существами!",
            {
                { L"Дать отпор",
                    {
                        L"Дать отпор",
                        L"Вы защитили лагерь, но потратили\n много сил.",
                        true,
                        0, 0, -3, 0
                    }
                },
                { L"Спрятаться",
                    {
                        L"Спрятаться",
                        L"Существа ушли, но испортили \nчасть припасов.",
                        false,
                        -2, -1, 0, 0
                    }
                }
            }
        };

        alienEvents["3_1"] = {
            L"Пришельцы предлагают «энергоягоду» за 2 воды. Согласиться?",
            {
                { L"Согласиться",
                    {
                        L"Согласиться",
                        L"Ягода даёт +5 энергии!",
                        true,
                        0, -2, 5, 1
                    }
                },
                { L"Отказаться",
                    {
                        L"Отказаться",
                        L"Они улетели без конфликта.",
                        false,
                        0, 0, 0, -1
                    }
                }
            }
        };

        alienEvents["3_2"] = {
            L"Пришелец задаёт загадку: «Что идёт вверх и вниз, но не движется?» (ответ: лестница)",
            {
                { L"Ответить: лестница",
                    {
                        L"Ответить: лестница",
                        L"Они радостно пищат! Дарят вам 1 тушёнку.",
                        true,
                        1, 0, 0, 2
                    }
                },
                { L"Не отвечать",
                    {
                        L"Не отвечать",
                        L"Пришельцы разочарованно уходят.",
                        false,
                        0, 0, 0, -1
                    }
                }
            }
        };

        alienEvents["3_3"] = {
            L"Пришельцы приглашают вас на их корабль. Лететь?",
            {
                { L"Лететь",
                    {
                        L"Лететь",
                        L"Вы провели день среди звёзд!\n Они научили вас новым технологиям.",
                        true,
                        0, 0, 3, 3
                    }
                },
                { L"Остаться",
                    {
                        L"Остаться",
                        L"Они кивают: «Когда будешь готов...»",
                        false,
                        0, 0, 0, 1
                    }
                }
            }
        };
        alienEvents["3_4"] = {
    L"Пришельцы показывают странное растение. Попробовать ягоду?",
    {
        { L"Попробовать",
            {
                L"Попробовать",
                L"Ягода даёт невероятную бодрость!\n (+5 энергии, но -1 доверие из-за вашей жадности)",
                true,
                0, 0, 5, -1
            }
        },
        { L"Вежливо отказаться",
            {
                L"Вежливо отказаться",
                L"Пришельцы уважают вашу осторожность.\n Доверие растёт.",
                false,
                0, 0, 0, 2
            }
        }
    }
        };

        alienEvents["3_5"] = {
            L"Один пришелец получил травму. Помочь?",
            {
                { L"Использовать аптечку",
                    {
                        L"Использовать аптечку",
                        L"Пришелец выздоровел! Они дарят вам\n устройство для воды. \n(-1 еда, +2 вода, +3 доверие)",
                        true,
                        -1, 2, 0, 3
                    }
                },
                { L"Извиниться",
                    {
                        L"Извиниться",
                        L"Вы не смогли помочь.\n Доверие немного снизилось.",
                        false,
                        0, 0, 0, -1
                    }
                }
            }
        };

        alienEvents["3_6"] = {
            L"Пришельцы предлагают сыграть в их игру. Согласиться?",
            {
                { L"Играть",
                    {
                        L"Играть",
                        L"Вы выиграли! Они в восторге и делятся \nтехнологиями. (+3 энергии, +4 доверие)",
                        true,
                        0, 0, 3, 4
                    }
                },
                { L"Отказаться",
                    {
                        L"Отказаться",
                        L"Пришельцы разочарованы. (-2 доверие)",
                        false,
                        0, 0, 0, -2
                    }
                }
            }
        };

        alienEvents["3_7"] = {
            L"Пришельцы просят образец вашей ДНК. Дать?",
            {
                { L"Разрешить",
                    {
                        L"Разрешить",
                        L"Они благодарны и дают вам\n устройство для еды.\n (+2 еда, но -1 энергия от процедуры)",
                        true,
                        2, 0, -1, 3
                    }
                },
                { L"Отказать",
                    {
                        L"Отказать",
                        L"Пришельцы понимают ваши опасения,\n но доверие снижено.",
                        false,
                        0, 0, 0, -1
                    }
                }
            }
        };

        alienEvents["3_8"] = {
            L"Пришельцы предлагают показать их мир через голограмму. Смотреть?",
            {
                { L"Смотреть",
                    {
                        L"Смотреть",
                        L"Невероятные виды! Вы узнали много нового.\n (+2 энергии, +3 доверие)",
                        true,
                        0, 0, 2, 3
                    }
                },
                { L"Занят",
                    {
                        L"Занят",
                        L"Вы упустили возможность.\n Пришельцы не настаивают.",
                        false,
                        0, 0, 0, 0
                    }
                }
            }
        };

        endings["hunger_death"] = {
            L"Голодная смерть",
            L"Ваши последние силы покидают тело. Вы падаете на холодный пол..."
        };

        endings["escape"] = {
            L"Возвращение",
            L"Земля. Карантин. Бесконечные допросы. Но вы живы..."
        };

        endings["alien_escape"] = {
            L"Новый дом",
            L"Их мир прекрасен. Фиолетовые океаны, города из света..."
        };

        endings["destroyed"] = {
            L"Разрушено",
            L"Последняя запись чёрного ящика: «Они стреляли без предупреждения»..."
        };
    }

    void loadDayBackground() {
        string bgPath = "IM/main/game_" + to_string(currentDay) + ".png";
        if (!backgroundTexture.loadFromFile(bgPath)) {
            cerr << "Не удалось загрузить фон для дня " << currentDay << endl;
        }
        background.setTexture(backgroundTexture);
        background.setScale(SCALE_X, SCALE_Y);
    }

    void selectRandomEvent() {


        if (currentDay == 2) {  // Тестовый вызов
            currentEvent = "1_3";
            lastEventInit.clear();

            return;
        }

        if (currentDay == 10) {  // Тестовый вызов
            currentEvent = "1_3";
            lastEventInit.clear();

            return;
        }

        // 30 и 31 дни - финал без событий
        if (currentDay >= 30) {
            currentEvent.clear();
            lastEventInit.clear();
            return;
        }


        static std::random_device rd;
        static std::mt19937 gen(rd());

        // Все возможные события
        vector<string> allEvents;

        // Мини-игры (всегда доступны)
        for (int i = 1; i <= 4; i++) {
            allEvents.push_back("1_" + to_string(i));
        }

        // Текстовые события
        for (int i = 1; i <= 10; i++) {
            allEvents.push_back("2_" + to_string(i));
        }

        // События с пришельцами (только после 10 дня)
        if (currentDay >= 10) {
            for (int i = 1; i <= 8; i++) {
                allEvents.push_back("3_" + to_string(i));
            }
        }

        // Фильтруем события, которые были в последние 15 дней
        vector<string> availableEvents;
        for (const auto& event : allEvents) {
            if (find(recentEventHistory.begin(), recentEventHistory.end(), event) == recentEventHistory.end()) {
                availableEvents.push_back(event);
            }
        }

        // Если все события уже были - очищаем историю (крайний случай)
        if (availableEvents.empty()) {
            recentEventHistory.clear();
            availableEvents = allEvents;
        }

        // Выбираем случайное событие
        std::uniform_int_distribution<> dist(0, availableEvents.size() - 1);
        currentEvent = availableEvents[dist(gen)];

        // Обновляем историю
        recentEventHistory.push_back(currentEvent);
        if (recentEventHistory.size() > NO_REPEAT_DAYS) {
            recentEventHistory.pop_front();
        }

        lastEventInit.clear();
    }

    void checkStarvation() {
        if (resources.getHunger() <= 0 || resources.getThirst() <= 0) {
            currentDay = 30;
            days[30].dynamicDescriptions["death"] =
                L"КРИТИЧЕСКОЕ ИСТОЩЕНИЕ\n\n"
                L"Без еды и воды ваше тело не смогло продолжать.\n"
                L"Сознание помутнело, силы покинули вас...\n\n"
                L"Последняя запись в журнале станции:\n"
                L"\"Экипаж не отвечает. Активирован карантинный режим.\"";
            currentEvent.clear();
            systemVisible = false;
            showEnding();
        }
    }

    void update() {
        resources.update();
        checkStarvation();

        if (currentDay >= 30) {
            if (!endingDisplayed) showEnding();
            return;
        }

        indicators.update(resources);

        if (days.find(currentDay) != days.end()) {
            dayText.setString(days[currentDay].title);

            if (systemVisible) {
                std::wstring description = days[currentDay].description;

                if (currentDay == 30) {
                    if (resources.getAlienTrust() >= 15) {
                        description = days[30].dynamicDescriptions.at("alien");
                    }
                    else if (resources.getAlienTrust() < 8) {
                        description = days[30].dynamicDescriptions.at("destroyed");
                    }
                    else if (resources.getFood() > 0 && resources.getWater() > 0 && resources.getAlienTrust() >= 8 && resources.getAlienTrust() < 15) {
                        description = days[30].dynamicDescriptions.at("escape");
                    }
                    else {
                        description = days[30].dynamicDescriptions.at("death");
                    }
                }

                std::wstring eventDesc = getEventDescription();
                eventText.setString(wrapText(description + L"\n\nТекущее событие: " + eventDesc,
                    textBackground.getSize().x - 40 * SCALE_X));

                if (currentEvent != lastEventInit) {
                    choiceButtons.clear();
                    choiceTexts.clear();
                    choiceKeys.clear();
                    selectedButtonIndex = -1;

                    if (!currentEvent.empty()) {
                        if (currentEvent[0] == '2') {
                            setupChoiceButtons(textEvents[currentEvent]);
                        }
                        else if (currentEvent[0] == '3') {
                            setupAlienChoiceButtons(alienEvents[currentEvent]);
                        }
                    }

                    lastEventInit = currentEvent;
                }
            }
        }

        resultText.setString(currentDay > 1 ? dayResults[currentDay - 1] : previousEventResult);
    }

    void draw(RenderWindow& window) {
        window.draw(background);
        window.draw(character);
        window.draw(sysBlock);

        indicators.draw(window);

        if (systemVisible) {
            window.draw(system);
            window.draw(exitSys);
            window.draw(nextDay);
            window.draw(textBackground);
            window.draw(dayText);
            window.draw(eventText);
            window.draw(resultText);

            if (currentEvent[0] == '1' && !miniGamePlayed) {
                window.draw(playGame);
            }

            if ((currentEvent[0] == '2' || currentEvent[0] == '3') && !choiceButtons.empty()) {
                for (size_t i = 0; i < choiceButtons.size(); ++i) {
                    window.draw(choiceButtons[i]);
                    window.draw(choiceTexts[i]);
                }
            }
        }

        interactionMenu.draw(window);
    }

    wstring getEventDescription() {
        if (currentEvent[0] == '1' && minigames.find(currentEvent) != minigames.end()) {
            return minigames[currentEvent].description;
        }
        else if (currentEvent[0] == '2' && textEvents.find(currentEvent) != textEvents.end()) {
            return textEvents[currentEvent].description;
        }
        else if (currentEvent[0] == '3' && alienEvents.find(currentEvent) != alienEvents.end()) {
            return alienEvents[currentEvent].description;
        }
        return L"Нет описания события";
    }

    void handleEvent(Event& event, RenderWindow& window) {
        if (event.type != Event::MouseButtonPressed || event.mouseButton.button != Mouse::Left)
            return;

        Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));

        if (!systemVisible && sysBlock.getGlobalBounds().contains(mousePos)) {
            systemVisible = true;
            interactionMenu.hide();
            return;
        }

        if (interactionMenu.isOpen()) {
            int choice = interactionMenu.handleClick(mousePos);
            if (choice == 1 && resources.getFood() > 0) {
                resources.addFood(-1); resources.addHunger(5);
            }
            if (choice == 2 && resources.getWater() > 0) {
                resources.addWater(-1); resources.addThirst(5);
            }
            interactionMenu.hide();
            return;
        }

        if (!systemVisible && character.getGlobalBounds().contains(mousePos)) {
            interactionMenu.show(character.getPosition() + Vector2f(0.f, -100.f * SCALE_Y), window.getSize());
            return;
        }

        if (!systemVisible) return;

        if (exitSys.getGlobalBounds().contains(mousePos)) {
            systemVisible = false;
            return;
        }

        if (nextDay.getGlobalBounds().contains(mousePos)) {
            if (eventCompleted || currentEvent.empty())
                goToNextDay();
            return;
        }

        if (playGame.getGlobalBounds().contains(mousePos) && currentEvent[0] == '1' && !miniGamePlayed) {
            startEvent(window);
            return;
        }

        if ((currentEvent[0] == '2' || currentEvent[0] == '3') && !choiceButtons.empty()) {
            for (size_t i = 0; i < choiceButtons.size(); ++i) {
                if (choiceButtons[i].getGlobalBounds().contains(mousePos)) {
                    if (selectedButtonIndex != -1)
                        choiceButtons[selectedButtonIndex].setFillColor(Color(194, 140, 93));

                    choiceButtons[i].setFillColor(Color(109, 73, 41));
                    selectedButtonIndex = static_cast<int>(i);

                    const auto& choice = (currentEvent[0] == '2' ?
                        textEvents[currentEvent].choices.at(choiceKeys[i]) :
                        alienEvents[currentEvent].choices.at(choiceKeys[i]));

                    previousEventResult = choice.resultText;
                    dayResults[currentDay] = previousEventResult;
                    eventCompleted = true;
                    break;
                }
            }
        }
    }

    void goToNextDay() {
        if (selectedButtonIndex != -1) {
            const auto& choice = (currentEvent[0] == '2' ?
                textEvents[currentEvent].choices.at(choiceKeys[selectedButtonIndex]) :
                alienEvents[currentEvent].choices.at(choiceKeys[selectedButtonIndex]));
            resources.addFood(choice.food);
            resources.addWater(choice.water);
            resources.addEnergy(choice.energy);
            resources.addAlienTrust(choice.alienTrust);
        }

        resources.addHunger(-(1 + rand() % 2));
        resources.addThirst(-(1 + rand() % 2));
        resources.addEnergy(-1);

        checkStarvation();
        if (currentDay == 31) return;

        selectedButtonIndex = -1;
        choiceButtons.clear();
        choiceTexts.clear();
        choiceKeys.clear();
        lastEventInit.clear();
        eventCompleted = false;
        miniGamePlayed = false;
        currentDay++;
        if (currentDay < 30) {
            loadDayBackground();
            selectRandomEvent();
            systemVisible = false;
            previousEventResult.clear();
        }
        else if (currentDay == 30) {
            loadDayBackground();
            currentEvent.clear();
            systemVisible = false;
            previousEventResult.clear();
        }
    }

    void startMiniGame(RenderWindow& mainWindow) {
        if (currentEvent == "1_1") {
            runWireGame(mainWindow, *this);
        }
        else if (currentEvent == "1_2") {
            runMeteorGame(mainWindow, *this);
        }
        else if (currentEvent == "1_3") {
            runCodeGame(mainWindow, *this);
        }
        else if (currentEvent == "1_4") {
            runPuzzleGame(mainWindow, *this);
        }
    }

    void startEvent(RenderWindow& mainWindow) {
        miniGamePlayed = true;

        if (!currentEvent.empty()) {
            switch (currentEvent[0]) {
            case '1': startMiniGame(mainWindow); break;
            case '2': case '3': systemVisible = true; break;
            }
        }
    }

    void processGameResult(bool win) {
        if (minigames.find(currentEvent) != minigames.end()) {
            const auto& res = win ? minigames[currentEvent].winResult
                : minigames[currentEvent].loseResult;
            previousEventResult = res.text;
            dayResults[currentDay - 1] = previousEventResult;
            resources.addFood(res.food);
            resources.addWater(res.water);
            resources.addEnergy(res.energy);
            resources.addAlienTrust(res.alienTrust);
            miniGamePlayed = true;
            eventCompleted = true;
            systemVisible = true;
            interactionMenu.hide();
        }
    }

    string determineEndingType() {
        if (resources.getHunger() <= 0 || resources.getThirst() <= 0) {
            return "hunger_death";
        }
        if (resources.getAlienTrust() >= 15) {
            return "alien_escape";
        }
        if (resources.getFood() > 0 && resources.getWater() > 0 &&
            resources.getAlienTrust() >= 8 && resources.getAlienTrust() < 15) {
            return "escape";
        }
        return "destroyed";
    }

    wstring getEndingStats() const {
        return L"Итоги:\n"
            L"Текущий запас тушёнки: " + to_wstring(resources.getFood()) + L"\n" +
            L"Текущий запас воды: " + to_wstring(resources.getWater()) + L"\n" +
            L"Уровень голода: " + to_wstring(resources.getHunger()) + L"/" + to_wstring(resources.getMaxHunger()) + L"\n" +
            L"Уровень жажды: " + to_wstring(resources.getThirst()) + L"/" + to_wstring(resources.getMaxThirst()) + L"\n" +
            L"Доверие пришельцев: " + to_wstring(resources.getAlienTrust());
    }

    void showEnding() {
        if (endingDisplayed) return;
        endingDisplayed = true;
        endingFinished = false;

        string endingKey = determineEndingType();
        string texturePath =
            endingKey == "hunger_death" ? "IM/голод.png" :
            endingKey == "alien_escape" ? "IM/забрали.png" :
            endingKey == "destroyed" ? "IM/разрушают.png" :
            "IM/escape.png";

        RenderWindow endingWindow(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Конец игры");

        Texture endingTexture;
        Sprite endingSprite;
        if (!endingTexture.loadFromFile(texturePath)) {
            endingTexture.create(WINDOW_WIDTH, WINDOW_HEIGHT);
            Image black;
            black.create(WINDOW_WIDTH, WINDOW_HEIGHT, Color::Black);
            endingTexture.update(black);
        }
        endingSprite.setTexture(endingTexture);
        endingSprite.setScale(
            float(WINDOW_WIDTH) / endingTexture.getSize().x,
            float(WINDOW_HEIGHT) / endingTexture.getSize().y);

        Font uiFont;
        uiFont.loadFromFile("arial.ttf");
        Text title(endings[endingKey].title, uiFont, 80 * SCALE_X);
        Text desc(endings[endingKey].description, uiFont, 36 * SCALE_X);
        Text stats(getEndingStats(), uiFont, 30 * SCALE_X);
        stats.setFillColor(Color::White);

        title.setPosition(WINDOW_WIDTH / 2.f - title.getLocalBounds().width / 2.f, 80.f * SCALE_Y);
        desc.setPosition(WINDOW_WIDTH / 2.f - desc.getLocalBounds().width / 2.f, 200.f * SCALE_Y);
        stats.setPosition(WINDOW_WIDTH / 2.f - stats.getLocalBounds().width / 2.f, 300.f * SCALE_Y);

        RectangleShape line(Vector2f(600 * SCALE_X, 2));
        line.setFillColor(Color::White);
        line.setPosition(WINDOW_WIDTH / 2.f - 300 * SCALE_X, 280.f * SCALE_Y);

        RectangleShape dim(Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
        dim.setFillColor(Color(0, 0, 0, 100));

        while (endingWindow.isOpen()) {
            Event e;
            while (endingWindow.pollEvent(e)) {
                if (e.type == Event::Closed ||
                    (e.type == Event::KeyPressed && e.key.code == Keyboard::Escape)) {
                    endingFinished = true;
                    endingWindow.close();
                }
            }

            endingWindow.clear();
            endingWindow.draw(endingSprite);
            endingWindow.draw(dim);
            endingWindow.draw(title);
            endingWindow.draw(desc);
            endingWindow.draw(line);
            endingWindow.draw(stats);
            endingWindow.display();
        }

        endingFinished = true;
    }
};

class CodeGame {
private:
    /* ---------- графика и ресурсы ---------- */
    RenderWindow window;
    Texture backgroundTexture, buttonTextures[8];
    Sprite  background,            // фон
            buttons[8];            // восемь кнопок

    Font font;
    Text timerText, codeText;

    /* ---------- логика игры ---------- */
    Clock gameClock, buttonAnimClock;

    const float GAME_DURATION      = 10.f;   // секунд
    std::string targetCode, enteredCode;

    bool  isGameRunning = false;
    bool  gameWon       = false;
    int   pressedButton = -1;

    /* ---------- параметры анимации ---------- */
    static constexpr float BASE_BUTTON_SCALE   = 0.8f;            // 100 % → 80 %
    static constexpr float BUTTON_PRESS_SCALE  = BASE_BUTTON_SCALE * 0.9f; // 0.72
    static constexpr float ANIM_SPEED          = 0.1f;            // сек.
    float buttonAnimScale = BASE_BUTTON_SCALE;

    /* ---------- позиции кнопок ---------- */
    const Vector2f buttonPositions[8] = {
        {649.f * SCALE_X, 312.f * SCALE_Y}, {857.f * SCALE_X, 312.f * SCALE_Y},
        {1065.f * SCALE_X, 312.f * SCALE_Y}, {1273.f * SCALE_X, 312.f * SCALE_Y},
        {649.f * SCALE_X, 509.f * SCALE_Y}, {857.f * SCALE_X, 509.f * SCALE_Y},
        {1065.f * SCALE_X, 509.f * SCALE_Y}, {1273.f * SCALE_X, 509.f * SCALE_Y}
    };

    /* ---------- загрузка ресурсов ---------- */
    void loadResources() {
        /* фон */
        if (!backgroundTexture.loadFromFile("IM/game/kod.png"))
            throw std::runtime_error("kod.png not found");
        background.setTexture(backgroundTexture);
        background.setScale(SCALE_X, SCALE_Y);

        /* кнопки */
        for (int i = 0; i < 8; ++i) {
            buttonTextures[i].loadFromFile("IM/game/" + std::to_string(i + 1) + "k.png");
            buttons[i].setTexture(buttonTextures[i]);
            buttons[i].setOrigin(95, 95);                   // центр спрайта
            buttons[i].setPosition(buttonPositions[i]);
            buttons[i].setScale(BASE_BUTTON_SCALE, BASE_BUTTON_SCALE); // уменьшение на 20 %
        }

        /* шрифт и надписи */
        font.loadFromFile("NicoMoji-Regular.ttf");

        timerText.setFont(font);
        timerText.setCharacterSize(50 * SCALE_X);
        timerText.setFillColor(Color::White);
        timerText.setPosition(50 * SCALE_X, 50 * SCALE_Y);

        codeText.setFont(font);
        codeText.setCharacterSize(90 * SCALE_X);
        codeText.setFillColor(Color(29, 29, 29));
        codeText.setPosition(798.f * SCALE_X, 835.82f * SCALE_Y);
    }

    /* ---------- генерируем случайный пяти‑значный код ---------- */
    void generateRandomCode() {
        static std::mt19937 gen{ std::random_device{}() };
        std::uniform_int_distribution<> d(1, 8);

        targetCode.clear();
        for (int i = 0; i < 5; ++i) targetCode += std::to_string(d(gen));

        codeText.setString(targetCode);   // показываем загаданный код
    }

    /* ---------- обработка ввода ---------- */
    void handleInput() {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed)
                window.close();

            if (event.type == Event::MouseButtonPressed && event.mouseButton.button == Mouse::Left) {
                Vector2f mp = window.mapPixelToCoords(Mouse::getPosition(window));

                for (int i = 0; i < 8; ++i) {
                    if (buttons[i].getGlobalBounds().contains(mp)) {
                        pressedButton = i;
                        buttonAnimClock.restart();
                        enteredCode += std::to_string(i + 1);
                        checkCode();
                        break;
                    }
                }
            }
        }
    }

    /* ---------- анимация нажатия ---------- */
    void updateButtonAnimation() {
        if (pressedButton == -1) return;

        float t = buttonAnimClock.getElapsedTime().asSeconds();
        if (t < ANIM_SPEED) {
            // нажимаем (0.8 → 0.72)
            buttonAnimScale = BASE_BUTTON_SCALE -
                              (BASE_BUTTON_SCALE - BUTTON_PRESS_SCALE) * (t / ANIM_SPEED);
        } else if (t < ANIM_SPEED * 2) {
            // отпускаем (0.72 → 0.8)
            buttonAnimScale = BUTTON_PRESS_SCALE +
                              (BASE_BUTTON_SCALE - BUTTON_PRESS_SCALE) *
                              ((t - ANIM_SPEED) / ANIM_SPEED);
        } else {
            pressedButton   = -1;
            buttonAnimScale = BASE_BUTTON_SCALE;
        }
    }

    /* ---------- проверка кода ---------- */
    void checkCode() {
        if (enteredCode.size() != targetCode.size()) return;

        gameWon = (enteredCode == targetCode);
        enteredCode.clear();
        isGameRunning = false;
    }

    /* ---------- логика кадра ---------- */
    void update() {
        float left = GAME_DURATION - gameClock.getElapsedTime().asSeconds();
        if (left < 0) left = 0;
        timerText.setString("Time: " + std::to_string(static_cast<int>(std::ceil(left))));

        if (left <= 0) isGameRunning = false;

        updateButtonAnimation();
    }

    /* ---------- отрисовка ---------- */
    void draw() {
        window.clear();
        window.draw(background);

        /* кнопки */
        for (int i = 0; i < 8; ++i) {
            if (i == pressedButton)
                buttons[i].setScale(buttonAnimScale, buttonAnimScale);
            else
                buttons[i].setScale(BASE_BUTTON_SCALE, BASE_BUTTON_SCALE);

            window.draw(buttons[i]);
        }

        window.draw(timerText);
        window.draw(codeText);

        Text entered("Entered: " + enteredCode, font, 50 * SCALE_X);
        entered.setPosition(50 * SCALE_X, 120 * SCALE_Y);
        entered.setFillColor(Color::Yellow);
        window.draw(entered);

        /* финишное сообщение */
        if (!isGameRunning) {
            RectangleShape overlay(Vector2f(window.getSize()));
            overlay.setFillColor(Color(0, 0, 0, 150));
            window.draw(overlay);

            Text finish(gameWon ? "You Win!" : "Game Over!", font, 80 * SCALE_X);
            FloatRect r = finish.getLocalBounds();
            finish.setOrigin(r.left + r.width / 2, r.top + r.height / 2);
            finish.setPosition(window.getSize().x / 2.f, window.getSize().y / 2.f);
            finish.setFillColor(gameWon ? Color::Green : Color::Red);
            window.draw(finish);

            window.display();
            std::this_thread::sleep_for(2s);
            window.close();
        } else {
            window.display();
        }
    }

public:
    /* ---------- основной цикл ---------- */
    void run(RenderWindow& mainWindow) {
        window.create(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Code Game");
        mainWindow.setVisible(false);

        loadResources();
        generateRandomCode();

        gameClock.restart();
        isGameRunning = true;
        gameWon       = false;
        enteredCode.clear();

        while (window.isOpen() && isGameRunning) {
            handleInput();
            update();
            draw();
        }

        mainWindow.setVisible(true);
        mainWindow.requestFocus();
    }

    bool isWin() const { return gameWon; }
};

/* ------------------------------------------------------------------
 * вспомогательная функция запуска игры из вашего GameDay / главного окна
 * ------------------------------------------------------------------ */
inline void runCodeGame(RenderWindow& hostWnd, GameDay& gd) {
    Music gameMusic;
    if (!gameMusic.openFromFile("IM/для_кода.mp3"))
        std::cerr << "Failed to load code‑game music\n";
    else {
        gameMusic.setLoop(true);
        gameMusic.setVolume(50.f);
        gameMusic.play();
    }

    CodeGame game;
    game.run(hostWnd);

    gd.processGameResult(game.isWin());
    gameMusic.stop();
}

class PuzzleGame {
private:
    RenderWindow window;
    Texture backgroundTexture;
    Texture pieceTextures[35];
    Sprite background;
    Sprite pieces[35];
    bool piecesCorrect[35];
    Clock animationClock;
    int animatingPiece = -1;
    float animScale = 1.0f;
    bool gameCompleted = false;
    Font font;
    Text completionText;
    Clock completionClock;
    Vector2f pieceSize;
    Vector2f puzzleOffset;

public:
    PuzzleGame() : gameCompleted(false) {
        if (!backgroundTexture.loadFromFile("IM/main/фон_пазл.png")) {
            cerr << "Failed to load puzzle background" << endl;
        }
        background.setTexture(backgroundTexture);

        if (!font.loadFromFile("NicoMoji-Regular.ttf")) {
            cerr << "Failed to load font" << endl;
        }
        completionText.setFont(font);
        completionText.setString("You Win!");
        completionText.setCharacterSize(80 * SCALE_X);
        completionText.setFillColor(Color::Green);
        completionText.setStyle(Text::Bold);

        if (!pieceTextures[0].loadFromFile("IM/main/puzle/p1.png")) {
            cerr << "Failed to load puzzle piece 1" << endl;
        }
        pieceSize = Vector2f(pieceTextures[0].getSize());

        FloatRect textRect = completionText.getLocalBounds();
        completionText.setOrigin(textRect.left + textRect.width / 2.0f,
            textRect.top + textRect.height / 2.0f);

        for (int i = 0; i < 35; ++i) {
            if (!pieceTextures[i].loadFromFile("IM/main/puzle/p" + to_string(i + 1) + ".png")) {
                cerr << "Failed to load puzzle piece " << i + 1 << endl;
            }
            pieces[i].setTexture(pieceTextures[i]);
            pieces[i].setOrigin(pieceSize.x / 2, pieceSize.y / 2);

            int rotation = (rand() % 4) * 90;
            pieces[i].setRotation(rotation);

            piecesCorrect[i] = (rotation == 0);
        }
    }

    void run(RenderWindow& mainWindow) {
        window.create(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Puzzle Game");
        mainWindow.setVisible(false);

        Vector2f scaleFactors(
            window.getSize().x / background.getLocalBounds().width,
            window.getSize().y / background.getLocalBounds().height
        );
        background.setScale(scaleFactors);

        float totalPuzzleWidth = 7 * pieceSize.x * SCALE_X;
        float totalPuzzleHeight = 5 * pieceSize.y * SCALE_Y;
        puzzleOffset = Vector2f(
            (window.getSize().x - totalPuzzleWidth) / 2,
            (window.getSize().y - totalPuzzleHeight) / 2
        );

        for (int i = 0; i < 35; ++i) {
            int row = i / 7;
            int col = i % 7;
            pieces[i].setPosition(
                puzzleOffset.x + col * pieceSize.x * SCALE_X + pieceSize.x * SCALE_X / 2,
                puzzleOffset.y + row * pieceSize.y * SCALE_Y + pieceSize.y * SCALE_Y / 2
            );
            pieces[i].setScale(SCALE_X, SCALE_Y);
        }

        completionText.setPosition(window.getSize().x / 2, window.getSize().y / 2);

        while (window.isOpen()) {
            Event event;
            while (window.pollEvent(event)) {
                if (event.type == Event::Closed) {
                    window.close();
                }

                if (event.type == Event::MouseButtonPressed &&
                    event.mouseButton.button == Mouse::Left &&
                    !gameCompleted) {

                    Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));

                    for (int i = 0; i < 35; ++i) {
                        if (!piecesCorrect[i] && pieces[i].getGlobalBounds().contains(mousePos)) {
                            float newRotation = fmod(pieces[i].getRotation() + 90, 360);
                            pieces[i].setRotation(newRotation);

                            piecesCorrect[i] = (newRotation == 0);

                            if (piecesCorrect[i]) {
                                animatingPiece = i;
                                animationClock.restart();
                            }

                            break;
                        }
                    }

                    gameCompleted = true;
                    for (int i = 0; i < 35; ++i) {
                        if (!piecesCorrect[i]) {
                            gameCompleted = false;
                            break;
                        }
                    }

                    if (gameCompleted) {
                        completionClock.restart();
                    }
                }

                if ((event.type == Event::KeyPressed && event.key.code == Keyboard::Escape) ||
                    (gameCompleted && completionClock.getElapsedTime().asSeconds() > 3.0f)) {
                    window.close();
                }
            }

            if (animatingPiece != -1) {
                float elapsed = animationClock.getElapsedTime().asSeconds();

                if (elapsed < 0.5f) {
                    animScale = 1.0f + 0.5f * sin(elapsed * 3.14159f);
                }
                else if (elapsed < 1.0f) {
                    animScale = 1.5f - 0.5f * sin((elapsed - 0.5f) * 3.14159f);
                }
                else {
                    animScale = 1.0f;
                    animatingPiece = -1;
                }
            }

            window.clear();
            window.draw(background);

            for (int i = 0; i < 35; ++i) {
                if (i == animatingPiece) {
                    pieces[i].setScale(animScale * SCALE_X, animScale * SCALE_Y);
                }
                else {
                    pieces[i].setScale(SCALE_X, SCALE_Y);
                }
                window.draw(pieces[i]);
            }

            if (gameCompleted) {
                window.draw(completionText);
            }

            window.display();
        }

        mainWindow.setVisible(true);
    }
};

void runPuzzleGame(sf::RenderWindow& hostWindow, GameDay& gameDay) {
    sf::Music gameMusic;
    if (!gameMusic.openFromFile("IM/пазл_музыка.mp3")) {
        std::cerr << "Failed to load puzzle music\n";
    }
    else {
        gameMusic.setLoop(true);
        gameMusic.setVolume(50.f);
        gameMusic.play();
    }

    PuzzleGame game;
    game.run(hostWindow);

    gameDay.processGameResult(true);
    gameMusic.stop();
}

class MeteorGame {
private:
    RenderWindow window;
    Texture backgroundTexture, meteorTexture, crosshairTexture;
    Sprite background, crosshair;
    Font font;
    Text timerText;
    View view;

    struct Meteor {
        Sprite sprite;
        float rotationSpeed;
        float initialScale;
        Clock lifeClock;
        bool active = true;
    };

    vector<Meteor> meteors;
    Clock gameClock, spawnClock, gameEndClock;

    float gameDuration = 30.f;
    float meteorLifetime = 7.f;
    int   score = 0;
    bool  isGameRunning = false;
    bool  gameOver = false;
    bool  gameWon = false;
    bool  mousePressed = false;
    const int screenMargin = 150 * SCALE_X;

    void loadTextures() {
        if (!backgroundTexture.loadFromFile("IM/game/meteor.png")) {
            backgroundTexture.create(WINDOW_WIDTH, WINDOW_HEIGHT);
            backgroundTexture.setRepeated(true);
        }
        background.setTexture(backgroundTexture);

        if (!meteorTexture.loadFromFile("IM/game/meteorit.png")) {
            meteorTexture.create(100 * SCALE_X, 100 * SCALE_Y);
            Image img;
            img.create(100 * SCALE_X, 100 * SCALE_Y, Color(255, 0, 0, 200));
            meteorTexture.update(img);
        }

        if (!crosshairTexture.loadFromFile("IM/game/pricel.png")) {
            crosshairTexture.create(354 * SCALE_X, 343 * SCALE_Y);
            Image img;
            img.create(354 * SCALE_X, 343 * SCALE_Y, Color(0, 255, 0, 100));
            crosshairTexture.update(img);
        }
        crosshair.setTexture(crosshairTexture);
        crosshair.setOrigin(177 * SCALE_X, 171.5f * SCALE_Y);

        font.loadFromFile("NicoMoji-Regular.ttf");
        timerText.setFont(font);
        timerText.setCharacterSize(36 * SCALE_X);
        timerText.setFillColor(Color::White);
    }

    void scaleBackground() {
        Vector2u ws = window.getSize();
        Vector2u ts = backgroundTexture.getSize();
        background.setScale(float(ws.x) / ts.x, float(ws.y) / ts.y);
    }

    void spawnMeteor() {
        static mt19937 gen{ random_device{}() };
        uniform_int_distribution<> x(screenMargin, window.getSize().x - screenMargin);
        uniform_int_distribution<> y(screenMargin, window.getSize().y - screenMargin);
        uniform_real_distribution<> rot(-45.f, 45.f);
        uniform_real_distribution<> sc(0.3f, 0.6f);

        Meteor m;
        m.sprite.setTexture(meteorTexture);
        m.sprite.setOrigin(meteorTexture.getSize().x / 2, meteorTexture.getSize().y / 2);
        m.sprite.setPosition(x(gen), y(gen));
        m.rotationSpeed = rot(gen);
        m.initialScale = sc(gen);
        m.sprite.setScale(m.initialScale, m.initialScale);
        meteors.push_back(m);
    }

    void updateMeteors(float dt) {
        for (auto& m : meteors) {
            if (!m.active) continue;

            m.sprite.rotate(m.rotationSpeed * dt);
            float t = m.lifeClock.getElapsedTime().asSeconds();
            float k = 1.f + t * 0.15f;
            m.sprite.setScale(m.initialScale * k, m.initialScale * k);

            if (t >= meteorLifetime) {
                gameOver = true;
                gameEndClock.restart();
            }
        }

        meteors.erase(remove_if(meteors.begin(), meteors.end(),
            [](const Meteor& m) { return !m.active; }),
            meteors.end());
    }

    void handleInput() {
        Event e;
        while (window.pollEvent(e)) {
            if (e.type == Event::Closed)
                window.close();

            if (e.type == Event::MouseButtonPressed &&
                e.mouseButton.button == Mouse::Left)
                mousePressed = true;

            if (e.type == Event::MouseButtonReleased &&
                e.mouseButton.button == Mouse::Left && mousePressed) {
                checkMeteorHit();
                mousePressed = false;
            }

            if (e.type == Event::KeyPressed &&
                e.key.code == Keyboard::Escape)
                isGameRunning = false;
        }
    }

    void checkMeteorHit() {
        Vector2f mp = window.mapPixelToCoords(Mouse::getPosition(window));
        for (auto& m : meteors) {
            if (m.active && m.sprite.getGlobalBounds().contains(mp)) {
                m.active = false;
                score++;
                break;
            }
        }
    }

    void drawGame() {
        window.clear();
        window.draw(background);

        for (auto& m : meteors)
            if (m.active) window.draw(m.sprite);

        crosshair.setPosition(window.mapPixelToCoords(Mouse::getPosition(window)));
        window.draw(crosshair);

        float left = max(0.f, gameDuration - gameClock.getElapsedTime().asSeconds());
        timerText.setString("Time: " + to_string(int(ceil(left))) +
            "\nScore: " + to_string(score));
        timerText.setPosition(20 * SCALE_X, 20 * SCALE_Y);
        window.draw(timerText);

        if (left <= 0 && !gameOver) {
            gameWon = true;
            gameEndClock.restart();
        }

        if (gameOver || gameWon) {
            string s = gameOver ? "Game Over! Score: " : "You Win! Score: ";
            Text text(s + to_string(score), font, 50 * SCALE_X);
            text.setPosition(window.getSize().x / 2 - 200 * SCALE_X, window.getSize().y / 2 - 50 * SCALE_Y);
            window.draw(text);

            if (gameEndClock.getElapsedTime().asSeconds() > 2.f)
                isGameRunning = false;
        }

        window.display();
    }

public:
    void run(RenderWindow& hostWindow) {
        window.create(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Meteor Game");
        hostWindow.setVisible(false);

        window.setMouseCursorVisible(false);
        view = window.getDefaultView();
        window.setView(view);

        loadTextures();
        scaleBackground();

        meteors.clear();
        score = 0;
        gameClock.restart();
        spawnClock.restart();
        isGameRunning = true;
        gameOver = false;
        gameWon = false;

        while (window.isOpen() && isGameRunning) {
            if (spawnClock.getElapsedTime().asSeconds() > 1.f &&
                gameClock.getElapsedTime().asSeconds() < gameDuration &&
                !gameOver && !gameWon) {
                spawnMeteor();
                spawnClock.restart();
            }

            handleInput();
            if (!gameOver && !gameWon)
                updateMeteors(1.f / 60.f);

            drawGame();
        }

        window.close();
        hostWindow.setVisible(true);
    }

    bool isWin() const { return gameWon; }
};

inline void runMeteorGame(RenderWindow& hostWnd, GameDay& gd) {
    hostWnd.setVisible(false);

    RenderWindow window(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Meteor Game");
    window.setMouseCursorVisible(false);

    Texture backgroundTexture, meteorTexture, crosshairTexture;
    if (!backgroundTexture.loadFromFile("IM/game/meteor.png")) {
        backgroundTexture.create(WINDOW_WIDTH, WINDOW_HEIGHT);
    }
    if (!meteorTexture.loadFromFile("IM/game/meteorit.png")) {
        meteorTexture.create(100 * SCALE_X, 100 * SCALE_Y);
    }
    if (!crosshairTexture.loadFromFile("IM/game/pricel.png")) {
        crosshairTexture.create(354 * SCALE_X, 343 * SCALE_Y);
    }

    Sprite background(backgroundTexture), crosshair(crosshairTexture);
    crosshair.setOrigin(177 * SCALE_X, 171.5f * SCALE_Y);

    struct Meteor {
        Sprite sprite;
        float rotationSpeed;
        float initialScale;
        Clock lifeClock;
        bool active = true;
    };
    vector<Meteor> meteors;

    Font font;
    if (!font.loadFromFile("NicoMoji-Regular.ttf")) {
    }
    Text timerText("Time: 30", font, 36 * SCALE_X);
    timerText.setPosition(20 * SCALE_X, 20 * SCALE_Y);

    Clock gameClock, spawnClock;
    float gameDuration = 30.f;
    float meteorLifetime = 7.f;
    int score = 0;
    bool gameWon = false;
    bool gameOver = false;

    while (window.isOpen()) {
        Event e;
        while (window.pollEvent(e)) {
            if (e.type == Event::Closed ||
                (e.type == Event::KeyPressed && e.key.code == Keyboard::Escape)) {
                window.close();
            }
        }

        if (spawnClock.getElapsedTime().asSeconds() > 1.f &&
            gameClock.getElapsedTime().asSeconds() < gameDuration && !gameOver) {
            Meteor m;
            m.sprite.setTexture(meteorTexture);
            m.sprite.setOrigin(meteorTexture.getSize().x / 2, meteorTexture.getSize().y / 2);
           m.sprite.setPosition(
    rand() % static_cast<int>(window.getSize().x - 200 * SCALE_X) + 100 * SCALE_X,
    rand() % static_cast<int>(window.getSize().y - 200 * SCALE_Y) + 100 * SCALE_Y
);
            m.rotationSpeed = (rand() % 90) - 45;
            m.initialScale = 0.3f + (rand() % 30) / 100.f;
            m.sprite.setScale(m.initialScale, m.initialScale);
            m.lifeClock.restart();
            meteors.push_back(m);
            spawnClock.restart();
        }

        for (auto& m : meteors) {
            if (!m.active) continue;

            m.sprite.rotate(m.rotationSpeed * 1.f / 60.f);
            float t = m.lifeClock.getElapsedTime().asSeconds();
            float k = 1.f + t * 0.15f;
            m.sprite.setScale(m.initialScale * k, m.initialScale * k);

            if (t >= meteorLifetime) {
                gameOver = true;
                gameWon = false;
                break;
            }
        }

        if (Mouse::isButtonPressed(Mouse::Left)) {
            Vector2f mp = window.mapPixelToCoords(Mouse::getPosition(window));
            for (auto& m : meteors) {
                if (m.active && m.sprite.getGlobalBounds().contains(mp)) {
                    m.active = false;
                    score++;
                    break;
                }
            }
        }

        float left = max(0.f, gameDuration - gameClock.getElapsedTime().asSeconds());
        timerText.setString("Time: " + to_string(int(ceil(left))) +
            "\nScore: " + to_string(score));

        if (left <= 0 && !gameOver) {
            gameWon = (score >= 15);
            gameOver = true;
        }

        window.clear();
        window.draw(background);

        for (auto& m : meteors) {
            if (m.active) window.draw(m.sprite);
        }

        crosshair.setPosition(window.mapPixelToCoords(Mouse::getPosition(window)));
        window.draw(crosshair);
        window.draw(timerText);

        if (gameOver) {
            RectangleShape overlay(Vector2f(window.getSize()));
            overlay.setFillColor(Color(0, 0, 0, 150));
            window.draw(overlay);

            Text resultText(gameWon ? "You Win!" : "Game Over", font, 80 * SCALE_X);
            resultText.setPosition(window.getSize().x / 2 - resultText.getLocalBounds().width / 2,
                window.getSize().y / 2 - 50 * SCALE_Y);

            Text scoreText("Score: " + to_string(score), font, 50 * SCALE_X);
            scoreText.setPosition(window.getSize().x / 2 - scoreText.getLocalBounds().width / 2,
                window.getSize().y / 2 + 50 * SCALE_Y);

            window.draw(resultText);
            window.draw(scoreText);
            window.display();

            sleep(seconds(2));
            break;
        }

        window.display();
    }

    window.close();
    hostWnd.setVisible(true);
    gd.processGameResult(gameWon);
}

class WireGame {
private:
    struct Wire {
        RectangleShape startRect;
        RectangleShape endRect;
        RectangleShape line;
        bool connected = false;
    };

    vector<Wire> wires;
    Wire* activeWire = nullptr;
    Vector2f dragOffset;
    Font font;
    Text instructionText;
    Texture backgroundTexture;
    Sprite background;
    bool gameCompleted = false;

    const float wireThickness = 32.f * SCALE_X;
    const float rectWidth = 100.f * SCALE_X;
    const float rectHeight = 40.f * SCALE_Y;
    const float sideOffset = 580.f * SCALE_X;
    const float verticalSpacing = 220.f * SCALE_Y;

public:
    WireGame(RenderWindow& window) : gameCompleted(false) {
        if (!backgroundTexture.loadFromFile("IM/game/electr.png")) {
            throw runtime_error("Failed to load background texture");
        }
        background.setTexture(backgroundTexture);
        scaleBackground(window);

        setupWires(window);
        setupText(window);
    }

    void scaleBackground(RenderWindow& window) {
        float scaleX = static_cast<float>(window.getSize().x) / backgroundTexture.getSize().x;
        float scaleY = static_cast<float>(window.getSize().y) / backgroundTexture.getSize().y;
        background.setScale(scaleX, scaleY);
    }

    void setupWires(RenderWindow& window) {
        Vector2f center(window.getSize().x / 2, window.getSize().y / 2);

        vector<Color> colors = {
            Color(255, 50, 50),
            Color(50, 255, 50),
            Color(50, 50, 255),
            Color(255, 255, 50)
        };

        vector<float> verticalPositions = {
            center.y - verticalSpacing * 1.5f,
            center.y - verticalSpacing * 0.5f,
            center.y + verticalSpacing * 0.5f,
            center.y + verticalSpacing * 1.5f
        };

        vector<float> endYs = verticalPositions;
        shuffle(endYs.begin(), endYs.end(), default_random_engine(time(0)));

        for (size_t i = 0; i < verticalPositions.size(); ++i) {
            Wire wire;

            wire.startRect.setSize(Vector2f(rectWidth, rectHeight));
            wire.startRect.setFillColor(colors[i]);
            wire.startRect.setOrigin(rectWidth / 2, rectHeight / 2);
            wire.startRect.setPosition(center.x - sideOffset, verticalPositions[i]);

            wire.endRect.setSize(Vector2f(rectWidth, rectHeight));
            wire.endRect.setFillColor(colors[i]);
            wire.endRect.setOrigin(rectWidth / 2, rectHeight / 2);
            wire.endRect.setPosition(center.x + sideOffset, endYs[i]);

            wire.line.setFillColor(colors[i]);
            wire.line.setSize(Vector2f(0, wireThickness));
            wire.line.setPosition(center.x - sideOffset, verticalPositions[i]);
            wire.line.setOrigin(0, wireThickness / 2);

            wires.push_back(wire);
        }
    }

    void setupText(RenderWindow& window) {
        if (!font.loadFromFile("NicoMoji-Regular.ttf")) {
            cerr << "Failed to load font" << endl;
        }
        instructionText.setFont(font);
        instructionText.setString("Connect all wires before time runs out!");
        instructionText.setCharacterSize(40 * SCALE_X);
        instructionText.setFillColor(Color::White);
        instructionText.setOrigin(instructionText.getLocalBounds().width / 2, 0);
        instructionText.setPosition(window.getSize().x / 2, 50 * SCALE_Y);
    }

    void handleEvents(RenderWindow& window) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
                return;
            }

            Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));

            if (event.type == Event::MouseButtonPressed && event.mouseButton.button == Mouse::Left) {
                for (auto& wire : wires) {
                    if (wire.startRect.getGlobalBounds().contains(mousePos) && !wire.connected) {
                        activeWire = &wire;
                        dragOffset = wire.startRect.getPosition() - mousePos;
                        break;
                    }
                }
            }
            else if (event.type == Event::MouseButtonReleased && event.mouseButton.button == Mouse::Left && activeWire) {
                if (activeWire->endRect.getGlobalBounds().contains(mousePos)) {
                    activeWire->connected = true;
                    updateWireLine(*activeWire, activeWire->endRect.getPosition());

                    gameCompleted = all_of(wires.begin(), wires.end(), [](const Wire& w) { return w.connected; });
                }
                else {
                    updateWireLine(*activeWire, activeWire->startRect.getPosition());
                }
                activeWire = nullptr;
            }
            else if (event.type == Event::MouseMoved && activeWire) {
                updateWireLine(*activeWire, mousePos + dragOffset);
            }
        }
    }

    void updateWireLine(Wire& wire, const Vector2f& endPos) {
        Vector2f startPos = wire.line.getPosition();
        Vector2f delta = endPos - startPos;

        float length = sqrt(delta.x * delta.x + delta.y * delta.y);
        wire.line.setSize(Vector2f(length, wireThickness));

        float angle = atan2(delta.y, delta.x) * 180 / 3.14159f;
        wire.line.setRotation(angle);
    }

    void draw(RenderWindow& window) {
        window.clear();
        window.draw(background);

        for (const auto& wire : wires) {
            window.draw(wire.line);
        }

        for (const auto& wire : wires) {
            window.draw(wire.endRect);
        }

        for (const auto& wire : wires) {
            window.draw(wire.startRect);
        }

        window.draw(instructionText);
    }

    bool isCompleted() const {
        return gameCompleted;
    }
};

void runWireGame(RenderWindow& hostWnd, GameDay& gd)
{
    RenderWindow wireWin(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Wire Game");
    wireWin.setVerticalSyncEnabled(true);
    hostWnd.setVisible(false);

    View view(FloatRect(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT));
    wireWin.setView(view);

    WireGame game(wireWin);

    Font font;            font.loadFromFile("NicoMoji-Regular.ttf");
    Text timerT("Time: 20", font, 60 * SCALE_X);
    timerT.setFillColor(Color::White);
    timerT.setPosition(40 * SCALE_X, 40 * SCALE_Y);

    Clock clock;          const float LIMIT = 20.f;

    while (wireWin.isOpen()) {
        game.handleEvents(wireWin);

        if (game.isCompleted() || clock.getElapsedTime().asSeconds() >= LIMIT) {
            bool win = game.isCompleted();
            gd.processGameResult(win);
            sleep(milliseconds(500));
            wireWin.close();
            break;
        }

        float left = LIMIT - clock.getElapsedTime().asSeconds();
        timerT.setString("Time: " + to_string(int(ceil(left))));

        wireWin.clear(Color::Black);
        wireWin.setView(view);
        game.draw(wireWin);
        wireWin.draw(timerT);
        wireWin.display();
    }

    hostWnd.setVisible(true);
    hostWnd.requestFocus();
}

void showIntro(RenderWindow& window) {
    SoundBuffer flashBuffer;
    if (!flashBuffer.loadFromFile("IM/2.mp3")) {
    }
    Sound flashSound(flashBuffer);
    bool soundPlayed = false;

    Texture frames[14];
    for (int i = 0; i < 14; i++) {
        if (!frames[i].loadFromFile("IM/intro/" + to_string(i + 1) + ".png")) {
            return;
        }
    }

    Sprite currentFrame;
    Clock frameTimer;
    Clock holdTimer;
    int frame = 0;
    Uint8 alpha = 0;
    RectangleShape darkenOverlay;
    darkenOverlay.setSize(Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
    darkenOverlay.setFillColor(Color(0, 0, 0, alpha));

    bool isHoldingFrame13 = false;

    while (window.isOpen() && frame < 14) {
        Event e;
        while (window.pollEvent(e)) {
            if (e.type == Event::Closed)
                window.close();
        }

        currentFrame.setTexture(frames[frame]);
        currentFrame.setScale(
            WINDOW_WIDTH / currentFrame.getLocalBounds().width,
            WINDOW_HEIGHT / currentFrame.getLocalBounds().height
        );

        if (frame < 11 && !soundPlayed) {
            flashSound.play();
            soundPlayed = true;
        }

        if (frame == 12 && !isHoldingFrame13) {
            if (frameTimer.getElapsedTime().asSeconds() > 0.15f) {
                isHoldingFrame13 = true;
                holdTimer.restart();
            }
        }

        if (frame == 13) {
            float elapsed = holdTimer.getElapsedTime().asSeconds();
            if (elapsed <= 4.0f) {
                alpha = static_cast<Uint8>(elapsed / 4.0f * 255);
                darkenOverlay.setFillColor(Color(0, 0, 0, alpha));
            }
        }

        window.clear();
        window.draw(currentFrame);

        if (frame == 13) {
            window.draw(darkenOverlay);
        }

        window.display();

        if (frame < 12 && frameTimer.getElapsedTime().asSeconds() > 0.15f) {
            frame++;
            frameTimer.restart();
        }
        else if (frame == 12 && isHoldingFrame13 && holdTimer.getElapsedTime().asSeconds() > 2.0f) {
            frame++;
            holdTimer.restart();
        }
        else if (frame == 13 && holdTimer.getElapsedTime().asSeconds() > 4.0f) {
            break;
        }
    }
}

void showGameIntro(RenderWindow& window) {
    const int FRAME_COUNT = 21;
    Texture frames[FRAME_COUNT];
    for (int i = 0; i < FRAME_COUNT; i++) {
        if (!frames[i].loadFromFile("IM/2077/2077_" + to_string(i + 1) + ".png")) {
            return;
        }
    }

    SoundBuffer introSoundBuffer;
    Sound introSound;
    if (!introSoundBuffer.loadFromFile("IM/интро2.wav")) {
    }
    else {
        introSound.setBuffer(introSoundBuffer);
        introSound.play();
    }

    RectangleShape skipButton(Vector2f(200 * SCALE_X, 50 * SCALE_Y));
    skipButton.setFillColor(Color(0, 0, 0, 150));
    skipButton.setOutlineThickness(1);
    skipButton.setOutlineColor(Color::Transparent);
    skipButton.setPosition(WINDOW_WIDTH / 2 - 100 * SCALE_X, WINDOW_HEIGHT - 80 * SCALE_Y);

    Text skipText;
    Font font;
    if (!font.loadFromFile("NicoMoji-Regular.ttf")) {
    }
    skipText.setFont(font);
    skipText.setString("   SKIP");
    skipText.setCharacterSize(24 * SCALE_X);
    skipText.setFillColor(Color::White);
    skipText.setPosition(skipButton.getPosition().x + 30 * SCALE_X, skipButton.getPosition().y + 10 * SCALE_Y);

    Sprite currentFrame;
    Clock frameTimer;
    Clock blinkTimer;
    int frame = 0;
    bool firstFrameShown = false;
    bool blinkState = true;
    bool skipRequested = false;

    struct FrameAnimation {
        float currentScale = 1.0f;
        float targetScale = 1.08f;
        Uint8 alpha = 0;
        float zoomDuration = 2.0f;
        float fadeDuration = 2.0f;
    };

    FrameAnimation anim16, anim17;
    anim16.targetScale = 1.07f;
    anim17.targetScale = 1.10f;

    RectangleShape darkenOverlay;
    darkenOverlay.setSize(Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));

    while (window.isOpen() && frame < FRAME_COUNT && !skipRequested) {
        Event e;
        while (window.pollEvent(e)) {
            if (e.type == Event::Closed) {
                window.close();
                return;
            }
            if (e.type == Event::KeyPressed && e.key.code == Keyboard::Escape) {
                return;
            }

            if (e.type == Event::MouseButtonPressed &&
                e.mouseButton.button == Mouse::Left) {
                Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));
                if (skipButton.getGlobalBounds().contains(mousePos)) {
                    skipRequested = true;
                }
            }
        }

        Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));
        if (skipButton.getGlobalBounds().contains(mousePos)) {
            skipButton.setFillColor(Color(50, 50, 50, 200));
        }
        else {
            skipButton.setFillColor(Color(0, 0, 0, 150));
        }

        currentFrame.setTexture(frames[frame]);
        currentFrame.setOrigin(
            currentFrame.getLocalBounds().width / 2,
            currentFrame.getLocalBounds().height / 2
        );
        currentFrame.setPosition(WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2);

        if (frame == 15) {
            float elapsed = frameTimer.getElapsedTime().asSeconds();

            if (elapsed <= anim16.zoomDuration) {
                float progress = elapsed / anim16.zoomDuration;
                anim16.currentScale = 1.0f + (anim16.targetScale - 1.0f) * progress;
            }
            else if (elapsed <= (anim16.zoomDuration + anim16.fadeDuration)) {
                float fadeProgress = (elapsed - anim16.zoomDuration) / anim16.fadeDuration;
                anim16.alpha = static_cast<Uint8>(fadeProgress * 255);
            }

            currentFrame.setScale(
                anim16.currentScale * WINDOW_WIDTH / currentFrame.getLocalBounds().width,
                anim16.currentScale * WINDOW_HEIGHT / currentFrame.getLocalBounds().height
            );
            darkenOverlay.setFillColor(Color(0, 0, 0, anim16.alpha));
        }
        else if (frame == 16) {
            float elapsed = frameTimer.getElapsedTime().asSeconds();

            if (elapsed <= anim17.zoomDuration) {
                float progress = elapsed / anim17.zoomDuration;
                anim17.currentScale = 1.0f + (anim17.targetScale - 1.0f) * progress;
            }
            else if (elapsed <= (anim17.zoomDuration + anim17.fadeDuration)) {
                float fadeProgress = (elapsed - anim17.zoomDuration) / anim17.fadeDuration;
                anim17.alpha = static_cast<Uint8>(fadeProgress * 255);
            }

            currentFrame.setScale(
                anim17.currentScale * WINDOW_WIDTH / currentFrame.getLocalBounds().width,
                anim17.currentScale * WINDOW_HEIGHT / currentFrame.getLocalBounds().height
            );
            darkenOverlay.setFillColor(Color(0, 0, 0, anim17.alpha));
        }
        else if (frame >= 17 && frame <= 20) {
            if (blinkTimer.getElapsedTime().asSeconds() > 0.3f) {
                blinkState = !blinkState;
                blinkTimer.restart();
            }
        }
        else {
            currentFrame.setScale(
                WINDOW_WIDTH / currentFrame.getLocalBounds().width,
                WINDOW_HEIGHT / currentFrame.getLocalBounds().height
            );
        }

        window.clear();

        if (frame >= 17 && frame <= 20) {
            if (blinkState) {
                window.draw(currentFrame);
            }
        }
        else {
            window.draw(currentFrame);
        }

        if ((frame == 15 && anim16.alpha > 0) || (frame == 16 && anim17.alpha > 0)) {
            window.draw(darkenOverlay);
        }

        window.draw(skipButton);
        window.draw(skipText);

        window.display();

        if (frame == 0 && !firstFrameShown) {
            if (frameTimer.getElapsedTime().asSeconds() > 3.0f) {
                firstFrameShown = true;
                frameTimer.restart();
                frame++;
            }
        }
        else if (frame > 0 && frame < 15) {
            if (frameTimer.getElapsedTime().asSeconds() > 0.1f) {
                frame++;
                frameTimer.restart();
            }
        }
        else if (frame == 15) {
            if (frameTimer.getElapsedTime().asSeconds() > (anim16.zoomDuration + anim16.fadeDuration)) {
                frame++;
                frameTimer.restart();
            }
        }
        else if (frame == 16) {
            if (frameTimer.getElapsedTime().asSeconds() > (anim17.zoomDuration + anim17.fadeDuration)) {
                frame++;
                blinkTimer.restart();
            }
        }
        else if (frame >= 17 && frame <= 20) {
            if (frameTimer.getElapsedTime().asSeconds() > 1.5f) {
                frame++;
                frameTimer.restart();
                blinkTimer.restart();
                blinkState = true;
            }
        }
    }

    introSound.stop();
}

void ShowAbout(RenderWindow& window, bool& returnToMenu) {
    Texture bgTextures[3];
    Texture helpButtonTexture;

    if (!helpButtonTexture.loadFromFile("IM/about/spr.png")) {
        cerr << "Failed to load help button texture" << endl;
        return;
    }

    for (int i = 0; i < 3; i++) {
        if (!bgTextures[i].loadFromFile("IM/about/about_" + to_string(i) + ".png")) {
            return;
        }
    }

    Sprite bgSprites[3];
    Sprite helpButton(helpButtonTexture);
    helpButton.setPosition(
        WINDOW_WIDTH / 2 - helpButtonTexture.getSize().x / 2 + 20 * SCALE_X,
        WINDOW_HEIGHT / 2 - helpButtonTexture.getSize().y / 2 + 215 * SCALE_Y
    );

    for (int i = 0; i < 3; i++) {
        bgSprites[i].setTexture(bgTextures[i]);
        Vector2f scaleFactors(
            WINDOW_WIDTH / bgSprites[i].getLocalBounds().width,
            WINDOW_HEIGHT / bgSprites[i].getLocalBounds().height
        );
        bgSprites[i].setScale(scaleFactors);
    }

    Clock frameClock;
    Clock fadeClock;
    int currentFrame = 0;
    bool fadeOut = false;
    const float frameTime = 0.3f;
    const float fadeTime = 0.5f;

    returnToMenu = false;

    while (window.isOpen() && !returnToMenu) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
                return;
            }
            if (event.type == Event::KeyPressed && event.key.code == Keyboard::Escape) {
                fadeOut = true;
                fadeClock.restart();
            }

            if (event.type == Event::MouseButtonPressed &&
                event.mouseButton.button == Mouse::Left) {
                Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));
                if (helpButton.getGlobalBounds().contains(mousePos)) {
#ifdef _WIN32
                    ShellExecuteA(NULL, "open", "spr.chm", NULL, NULL, SW_SHOW);
#endif
                }
            }
        }

        if (!fadeOut && frameClock.getElapsedTime().asSeconds() > frameTime) {
            currentFrame = (currentFrame + 1) % 3;
            frameClock.restart();
        }

        window.clear(Color::Black);
        window.draw(bgSprites[currentFrame]);
        window.draw(helpButton);

        if (fadeOut) {
            float progress = min(fadeClock.getElapsedTime().asSeconds() / fadeTime, 1.0f);
            RectangleShape fade;
            fade.setSize(Vector2f(WINDOW_WIDTH, WINDOW_HEIGHT));
            fade.setFillColor(Color(0, 0, 0, static_cast<Uint8>(progress * 255)));
            window.draw(fade);

            if (progress >= 1.0f) {
                returnToMenu = true;
            }
        }

        window.display();
    }
}

void mainGame(sf::RenderWindow& window, GameDay& gameDay) {
    sf::Music backgroundMusic;
    if (backgroundMusic.openFromFile("IM/фоноснигр.mp3")) {
        backgroundMusic.setLoop(true);
        backgroundMusic.setVolume(20.f);
        backgroundMusic.play();
    }

    while (window.isOpen()) {
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed)
                window.close();

            if (event.type == sf::Event::KeyPressed &&
                event.key.code == sf::Keyboard::Escape) {
                backgroundMusic.stop();
                return;
            }
            gameDay.handleEvent(event, window);
        }

        gameDay.update();

        if (gameDay.isEndingFinished()) {
            backgroundMusic.stop();
            return;
        }

        if (gameDay.getCurrentDay() == 30) {
            backgroundMusic.stop();
            gameDay.showEnding();
            return;
        }

        window.clear();
        gameDay.draw(window);
        window.display();
    }

    backgroundMusic.stop();
}

void menu(RenderWindow& window) {
    // Загрузка текстур
    Texture menu1t, menu2t, menu3t, menu4t, soundOnTexture, soundOffTexture;
    menu1t.loadFromFile("IM/play.png");
    menu2t.loadFromFile("IM/about the game.png");
    menu3t.loadFromFile("IM/sound.png");
    menu4t.loadFromFile("IM/Exit.png");
    soundOnTexture.loadFromFile("IM/sound_on.png");
    soundOffTexture.loadFromFile("IM/sound_off.png");

    Texture menuTextures[3];
    for (int i = 0; i < 3; i++) {
        menuTextures[i].loadFromFile("IM/main_" + to_string(i) + ".png");
    }

    // Создание спрайтов
    Sprite background(menuTextures[0]);
    Sprite menu1(menu1t), menu2(menu2t), menu3(menu3t), menu4(menu4t);
    Sprite soundState(soundOnTexture);

    // Установка масштаба
    const float buttonScale = 1.0f;
    menu1.setScale(SCALE_X * buttonScale, SCALE_Y * buttonScale);
    menu2.setScale(SCALE_X * buttonScale, SCALE_Y * buttonScale);
    menu3.setScale(SCALE_X * buttonScale, SCALE_Y * buttonScale);
    menu4.setScale(SCALE_X * buttonScale, SCALE_Y * buttonScale);
    soundState.setScale(SCALE_X * 0.8f, SCALE_Y * 0.8f);

    // Настройка заголовка (старый размер)
    Font font;
    font.loadFromFile("NicoMoji-Regular.ttf");
    Text title("Leaving the Earth", font, 150 * SCALE_X);
    title.setFillColor(Color(174, 164, 91));
    title.setPosition(
        WINDOW_WIDTH / 2 - title.getLocalBounds().width / 2,
        50 * SCALE_Y
    );

    // Позиционирование кнопок (опущены на 180 пикселей)
    const float buttonSpacing = 50 * SCALE_Y;
    const float verticalOffset = 180 * SCALE_Y; // Добавляем смещение вниз

    float startY = 200 * SCALE_Y + verticalOffset; // Начальная позиция с учетом смещения

    menu1.setPosition(
        WINDOW_WIDTH / 2 - menu1.getLocalBounds().width * SCALE_X * buttonScale / 2,
        startY
    );

    menu2.setPosition(
        WINDOW_WIDTH / 2 - menu2.getLocalBounds().width * SCALE_X * buttonScale / 2,
        startY + menu1.getLocalBounds().height * SCALE_Y * buttonScale + buttonSpacing
    );

    menu3.setPosition(
        WINDOW_WIDTH / 2 - menu3.getLocalBounds().width * SCALE_X * buttonScale / 2,
        startY + (menu1.getLocalBounds().height + menu2.getLocalBounds().height) * SCALE_Y * buttonScale + 2 * buttonSpacing
    );

    menu4.setPosition(
        WINDOW_WIDTH / 2 - menu4.getLocalBounds().width * SCALE_X * buttonScale / 2,
        startY + (menu1.getLocalBounds().height + menu2.getLocalBounds().height + menu3.getLocalBounds().height) * SCALE_Y * buttonScale + 3 * buttonSpacing
    );

    // Индикатор звука внизу экрана
    soundState.setPosition(
        WINDOW_WIDTH / 2 - soundState.getLocalBounds().width * SCALE_X * 0.8f / 2,
        WINDOW_HEIGHT - soundState.getLocalBounds().height * SCALE_Y * 0.8f - 20 * SCALE_Y
    );

    // Инициализация звуков
    static Music menuMusic;
    static bool isMusicPlaying = false;
    static bool isSoundOn = true;

    static bool firstRun = true;
    if (firstRun) {
        menuMusic.openFromFile("IM/menu.mp3");
        menuMusic.setLoop(true);
        menuMusic.play();
        isMusicPlaying = true;
        firstRun = false;
    }

    SoundBuffer buttonBuffer;
    buttonBuffer.loadFromFile("IM/нажатие.wav");
    Sound buttonSound(buttonBuffer);

    // Настройка анимации кнопок
    float menu1Scale = 1.0f, menu2Scale = 1.0f, menu3Scale = 1.0f, menu4Scale = 1.0f;
    const float HOVER_SCALE = 1.1f;
    const float SCALE_SPEED = 0.05f;

    bool canPressButton = true;
    Clock buttonCooldown, animClock;
    int currentFrame = 0;

    if (isSoundOn && !isMusicPlaying) {
        menuMusic.play();
        isMusicPlaying = true;
    }

    // Главный цикл меню
    while (window.isOpen()) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
            }
        }

        // Анимация фона
        if (animClock.getElapsedTime().asSeconds() > 0.3f) {
            currentFrame = (currentFrame + 1) % 3;
            background.setTexture(menuTextures[currentFrame]);
            animClock.restart();
        }

        // Обработка наведения на кнопки
        menu1.setColor(Color(174, 164, 91));
        menu2.setColor(Color(174, 164, 91));
        menu3.setColor(Color(174, 164, 91));
        menu4.setColor(Color(174, 164, 91));
        menu1Scale = menu2Scale = menu3Scale = menu4Scale = buttonScale;

        Vector2f mousePos = window.mapPixelToCoords(Mouse::getPosition(window));
        int hoveredButton = 0;

        if (menu1.getGlobalBounds().contains(mousePos)) {
            menu1.setColor(Color::White);
            hoveredButton = 1;
            menu1Scale = HOVER_SCALE;
        }
        else if (menu2.getGlobalBounds().contains(mousePos)) {
            menu2.setColor(Color::White);
            hoveredButton = 2;
            menu2Scale = HOVER_SCALE;
        }
        else if (menu3.getGlobalBounds().contains(mousePos)) {
            menu3.setColor(Color::White);
            hoveredButton = 3;
            menu3Scale = HOVER_SCALE;
        }
        else if (menu4.getGlobalBounds().contains(mousePos)) {
            menu4.setColor(Color::White);
            hoveredButton = 4;
            menu4Scale = HOVER_SCALE;
        }

        // Применение масштаба
        menu1.setScale(menu1Scale * SCALE_X, menu1Scale * SCALE_Y);
        menu2.setScale(menu2Scale * SCALE_X, menu2Scale * SCALE_Y);
        menu3.setScale(menu3Scale * SCALE_X, menu3Scale * SCALE_Y);
        menu4.setScale(menu4Scale * SCALE_X, menu4Scale * SCALE_Y);

        // Обработка кликов
        if (Mouse::isButtonPressed(Mouse::Left) && canPressButton) {
            if (isSoundOn) buttonSound.play();

            switch (hoveredButton) {
            case 1: {
                if (isSoundOn) menuMusic.pause();
                showGameIntro(window);
                GameDay gameDay;
                miniGame(window, gameDay);
                mainGame(window, gameDay);
                if (isSoundOn) menuMusic.play();
                break;
            }
            case 2: {
                bool shouldReturn = false;
                ShowAbout(window, shouldReturn);
                break;
            }
            case 3: {
                ToggleSound();
                isSoundOn = !gMuted;
                soundState.setTexture(gMuted ? soundOffTexture : soundOnTexture);
                if (gMuted) menuMusic.pause();
                else menuMusic.play();
                break;
            }
            case 4:
                window.close();
                break;
            }
            canPressButton = false;
            buttonCooldown.restart();
        }

        if (!canPressButton && buttonCooldown.getElapsedTime().asMilliseconds() > 300) {
            canPressButton = true;
        }

        // Отрисовка
        window.clear();
        window.draw(background);
        window.draw(title);
        window.draw(menu1);
        window.draw(menu2);
        window.draw(menu3);
        window.draw(menu4);
        window.draw(soundState);
        window.display();
    }
}


void miniGame(RenderWindow& window, GameDay& gameDay) {
    // 1. Инициализация звуков
    SoundBuffer backgroundSoundBuffer, runSoundBuffer, collectSoundBuffer, introEndSoundBuffer, flightSoundBuffer;
    Sound backgroundSound, runSound, collectSound, introEndSound, flightSound;

    backgroundSoundBuffer.loadFromFile("IM/игра_фон.mp3");
    backgroundSound.setBuffer(backgroundSoundBuffer);
    backgroundSound.setLoop(true);
    backgroundSound.play();

    runSoundBuffer.loadFromFile("IM/бег.mp3");
    runSound.setBuffer(runSoundBuffer);
    runSound.setLoop(true);

    collectSoundBuffer.loadFromFile("IM/сбор.mp3");
    collectSound.setBuffer(collectSoundBuffer);

    introEndSoundBuffer.loadFromFile("IM/беги.mp3");
    introEndSound.setBuffer(introEndSoundBuffer);

    flightSoundBuffer.loadFromFile("IM/полет.wav");
    flightSound.setBuffer(flightSoundBuffer);
    flightSound.setVolume(10);

    View defaultView = window.getDefaultView();

    // 2. Загрузка текстур
    Texture mapTexture, obstaclesTexture, playerTexture0, playerTexture1, playerIdleTexture;
    Texture stewTexture, waterTexture;

    if (!mapTexture.loadFromFile("IM/main_map.png") ||
        !obstaclesTexture.loadFromFile("IM/obstacles2.png") ||
        !playerTexture0.loadFromFile("IM/player_0.png") ||
        !playerTexture1.loadFromFile("IM/player_1.png") ||
        !playerIdleTexture.loadFromFile("IM/player_2.png") ||
        !stewTexture.loadFromFile("IM/stew.png") ||
        !waterTexture.loadFromFile("IM/water.png")) {
        return;
    }

    vector<Texture> timerTextures(31);
    for (int i = 0; i < 31; ++i) {
        if (!timerTextures[i].loadFromFile("IM/timer/timer_" + to_string(i) + ".png")) {
            return;
        }
    }

    // 3. Настройка коллизий и размеров
    Image collisionMap = obstaclesTexture.copyToImage();
    const float PLAYER_WIDTH = playerIdleTexture.getSize().x;
    const float PLAYER_HEIGHT = playerIdleTexture.getSize().y;
    const float GROUND_OFFSET = 5.f;
    const float COLLISION_REDUCTION = 0.7f;
    const float REDUCED_WIDTH = PLAYER_WIDTH * COLLISION_REDUCTION;
    const float REDUCED_HEIGHT = PLAYER_HEIGHT * COLLISION_REDUCTION;

    // 4. Создание спрайтов
    Sprite mapSprite(mapTexture);
    Sprite obstaclesSprite(obstaclesTexture);
    Sprite player(playerIdleTexture);
    Sprite timerSprite(timerTextures[0]);
    timerSprite.setPosition(0, 0);

    const int RESOURCE_COUNT = 12;
    vector<Sprite> stews(RESOURCE_COUNT), waters(RESOURCE_COUNT);
    vector<bool> stewCollected(RESOURCE_COUNT, false), waterCollected(RESOURCE_COUNT, false);

    // 5. Функция проверки коллизий
    auto checkCollision = [&](const Vector2f& pos) -> bool {
        FloatRect bounds(
            pos.x - REDUCED_WIDTH / 2,
            pos.y - REDUCED_HEIGHT + GROUND_OFFSET * COLLISION_REDUCTION,
            REDUCED_WIDTH,
            REDUCED_HEIGHT
        );

        vector<Vector2f> points = {
            {bounds.left, bounds.top},
            {bounds.left + bounds.width, bounds.top},
            {bounds.left, bounds.top + bounds.height},
            {bounds.left + bounds.width, bounds.top + bounds.height}
        };

        for (const auto& p : points) {
            if (p.x < 0 || p.y < 0 || p.x >= collisionMap.getSize().x || p.y >= collisionMap.getSize().y)
                continue;

            if (collisionMap.getPixel(static_cast<unsigned int>(p.x),
                static_cast<unsigned int>(p.y)).a > 128) {
                return true;
            }
        }
        return false;
        };

    // 6. Размещение ресурсов
    auto placeResources = [&](vector<Sprite>& resources, const Texture& texture, vector<bool>& collected) {
        const Uint8* pixels = collisionMap.getPixelsPtr();
        unsigned int width = collisionMap.getSize().x;
        unsigned int height = collisionMap.getSize().y;
        int textureWidth = texture.getSize().x;
        int textureHeight = texture.getSize().y;

        for (int i = 0; i < RESOURCE_COUNT; ++i) {
            resources[i].setTexture(texture);
            resources[i].setOrigin(textureWidth / 2, textureHeight / 2);

            bool positionValid = false;
            int attempts = 0;
            const int MAX_ATTEMPTS = 100;

            while (!positionValid && attempts < MAX_ATTEMPTS) {
                attempts++;
                float x = static_cast<float>(rand() % (width - textureWidth) + textureWidth / 2);
                float y = static_cast<float>(rand() % (height - textureHeight) + textureHeight / 2);

                bool canPlace = true;
                int startX = static_cast<int>(x - textureWidth / 2);
                int startY = static_cast<int>(y - textureHeight / 2);

                for (int py = startY; py < startY + textureHeight && canPlace; ++py) {
                    for (int px = startX; px < startX + textureWidth && canPlace; ++px) {
                        if (px >= 0 && py >= 0 && px < width && py < height) {
                            Uint8 alpha = pixels[(py * width + px) * 4 + 3];
                            if (alpha > 128) {
                                canPlace = false;
                            }
                        }
                        else {
                            canPlace = false;
                        }
                    }
                }

                if (canPlace) {
                    resources[i].setPosition(x, y);
                    positionValid = true;
                }
            }

            if (!positionValid) {
                float x = static_cast<float>(rand() % (width - 100) + 50);
                float y = static_cast<float>(rand() % (height - 100) + 50);
                resources[i].setPosition(x, y);
            }
        }
        };

    placeResources(stews, stewTexture, stewCollected);
    placeResources(waters, waterTexture, waterCollected);

    // 7. Настройка игрока
    player.setOrigin(PLAYER_WIDTH / 2, PLAYER_HEIGHT - GROUND_OFFSET);
    player.setPosition(1400.f, 1450.f);
    float playerSpeed = 300.f;

    Clock animationClock, gameTimer;
    bool currentFrame = false, isMoving = false, gameTimeExpired = false;
    int direction = 0, currentTimerFrame = 0;
    int stewCount = 0, waterCount = 0;
    View gameView = window.getDefaultView();
    gameView.setCenter(player.getPosition());

    // 8. Загрузка интро
    vector<Texture> introTextures(4);
    for (int i = 0; i < 4; ++i) {
        if (!introTextures[i].loadFromFile("IM/intro2/intro2_" + to_string(i) + ".png")) {
            return;
        }
    }

    // 9. Отображение интро
    Clock introClock;
    int currentIntroFrame = 0;
    Sprite introSprite(introTextures[0]);
    introSprite.setPosition(window.getSize().x / 2 - introTextures[0].getSize().x / 2,
        window.getSize().y / 2 - introTextures[0].getSize().y / 2);

    while (window.isOpen() && currentIntroFrame < 4) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
                return;
            }
            if (event.type == Event::KeyPressed && event.key.code == Keyboard::Escape) {
                return;
            }
        }

        if (introClock.getElapsedTime().asSeconds() > 0.5f) {
            currentIntroFrame++;
            if (currentIntroFrame < 4) {
                introSprite.setTexture(introTextures[currentIntroFrame]);
            }

            if (currentIntroFrame == 3) {
                introEndSound.play();
            }

            introClock.restart();
        }

        window.clear();
        window.setView(gameView);
        window.draw(mapSprite);
        for (int i = 0; i < RESOURCE_COUNT; ++i) {
            if (!stewCollected[i]) window.draw(stews[i]);
            if (!waterCollected[i]) window.draw(waters[i]);
        }
        window.draw(player);
        window.setView(defaultView);
        window.draw(introSprite);
        window.display();
        sleep(milliseconds(16));
    }

    // 10. Основной игровой цикл
    while (window.isOpen() && !gameTimeExpired) {
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) {
                window.close();
                return;
            }
            if (event.type == Event::KeyPressed && event.key.code == Keyboard::Escape) {
                return;
            }
        }

        float elapsedTime = gameTimer.getElapsedTime().asSeconds();
        int newTimerFrame = min(static_cast<int>(elapsedTime), 30);
        if (newTimerFrame != currentTimerFrame) {
            currentTimerFrame = newTimerFrame;
            timerSprite.setTexture(timerTextures[currentTimerFrame]);
        }
        if (elapsedTime >= 30.0f) gameTimeExpired = true;

        Vector2f movement(0.f, 0.f);
        isMoving = false;
        if (Keyboard::isKeyPressed(Keyboard::W)) { movement.y -= 1.f; direction = 3; isMoving = true; }
        if (Keyboard::isKeyPressed(Keyboard::S)) { movement.y += 1.f; direction = 0; isMoving = true; }
        if (Keyboard::isKeyPressed(Keyboard::A)) { movement.x -= 1.f; direction = 1; isMoving = true; }
        if (Keyboard::isKeyPressed(Keyboard::D)) { movement.x += 1.f; direction = 2; isMoving = true; }

        if (isMoving) {
            if (runSound.getStatus() != Sound::Playing) {
                runSound.play();
            }
        }
        else {
            runSound.stop();
        }

        if (isMoving) {
            if (animationClock.getElapsedTime().asSeconds() > 0.2f) {
                currentFrame = !currentFrame;
                animationClock.restart();
            }
            player.setTexture(currentFrame ? playerTexture1 : playerTexture0);
        }
        else {
            player.setTexture(playerIdleTexture);
        }

        switch (direction) {
        case 0: player.setRotation(0); break;
        case 1: player.setRotation(90); break;
        case 2: player.setRotation(-90); break;
        default: player.setRotation(180);
        }

        if (movement.x != 0.f || movement.y != 0.f) {
            float length = sqrt(movement.x * movement.x + movement.y * movement.y);
            movement = movement / length * playerSpeed * 1.f / 60.f;

            Vector2f newPos = player.getPosition();
            bool canMoveX = !checkCollision(Vector2f(newPos.x + movement.x, newPos.y));
            bool canMoveY = !checkCollision(Vector2f(newPos.x, newPos.y + movement.y));

            if (canMoveX) newPos.x += movement.x;
            if (canMoveY) newPos.y += movement.y;

            newPos.x = max(REDUCED_WIDTH / 2.f, min(newPos.x, static_cast<float>(mapTexture.getSize().x) - REDUCED_WIDTH / 2.f));
            newPos.y = max(REDUCED_HEIGHT - GROUND_OFFSET * COLLISION_REDUCTION,
                min(newPos.y, static_cast<float>(mapTexture.getSize().y) - GROUND_OFFSET * COLLISION_REDUCTION));

            player.setPosition(newPos);
            gameView.setCenter(newPos);
        }

        FloatRect playerBounds = player.getGlobalBounds();
        for (int i = 0; i < RESOURCE_COUNT; ++i) {
            if (!stewCollected[i] && playerBounds.intersects(stews[i].getGlobalBounds())) {
                stewCollected[i] = true;
                stewCount++;
                collectSound.play();
            }
            if (!waterCollected[i] && playerBounds.intersects(waters[i].getGlobalBounds())) {
                waterCollected[i] = true;
                waterCount++;
                collectSound.play();
            }
        }

        window.clear();
        window.setView(gameView);
        window.draw(mapSprite);
        for (int i = 0; i < RESOURCE_COUNT; ++i) {
            if (!stewCollected[i]) window.draw(stews[i]);
            if (!waterCollected[i]) window.draw(waters[i]);
        }
        window.draw(player);

        window.setView(defaultView);
        window.draw(timerSprite);

        Font font;
        if (font.loadFromFile("NicoMoji-Regular.ttf")) {
            Text resourceText;
            resourceText.setFont(font);
            resourceText.setString("Stew: " + to_string(stewCount) + "  Water: " + to_string(waterCount));
            resourceText.setCharacterSize(24);
            resourceText.setFillColor(Color::White);
            resourceText.setPosition(20, 20);
            window.draw(resourceText);
        }

        window.display();
    }

    // 11. Завершение игры
    backgroundSound.stop();
    runSound.stop();
    collectSound.stop();

    gameDay.getResources().addFood(stewCount);
    gameDay.getResources().addWater(waterCount);

    // 12. Финальное интро
    if (gameTimeExpired && window.isOpen()) {
        flightSound.play();

        Texture finalPhotoTexture;
        if (finalPhotoTexture.loadFromFile("IM/final_intro.png")) {
            Sprite finalSprite(finalPhotoTexture);
            finalSprite.setOrigin(finalPhotoTexture.getSize().x / 2, finalPhotoTexture.getSize().y / 2);
            finalSprite.setPosition(window.getSize().x / 2, window.getSize().y / 2);

            struct FinalAnimation {
                float currentScale = 1.0f;
                float targetScale = 1.2f;
                Uint8 alpha = 0;
                float zoomDuration = 2.0f;
                float fadeDuration = 2.0f;
            };

            FinalAnimation anim;
            RectangleShape darkenOverlay;
            darkenOverlay.setSize(Vector2f(window.getSize().x, window.getSize().y));
            darkenOverlay.setFillColor(Color::Transparent);

            Clock animationClock;
            bool animationComplete = false;

            while (window.isOpen() && !animationComplete) {
                float elapsed = animationClock.getElapsedTime().asSeconds();

                Event event;
                while (window.pollEvent(event)) {
                    if (event.type == Event::Closed) {
                        window.close();
                        return;
                    }
                    if (event.type == Event::KeyPressed && event.key.code == Keyboard::Escape) {
                        return;
                    }
                }

                if (elapsed <= anim.zoomDuration) {
                    float progress = elapsed / anim.zoomDuration;
                    anim.currentScale = 1.0f + (anim.targetScale - 1.0f) * progress;
                }
                else if (elapsed <= (anim.zoomDuration + anim.fadeDuration)) {
                    float fadeProgress = (elapsed - anim.zoomDuration) / anim.fadeDuration;
                    anim.alpha = static_cast<Uint8>(fadeProgress * 200);
                }
                else {
                    animationComplete = true;
                    anim.alpha = 200;
                }

                finalSprite.setScale(
                    anim.currentScale * window.getSize().x / finalPhotoTexture.getSize().x,
                    anim.currentScale * window.getSize().y / finalPhotoTexture.getSize().y
                );
                darkenOverlay.setFillColor(Color(0, 0, 0, anim.alpha));

                window.clear();
                window.setView(window.getDefaultView());
                window.draw(finalSprite);
                window.draw(darkenOverlay);
                window.display();

                sleep(milliseconds(16));
            }

            flightSound.stop();
        }
    }
}

int main() {
    srand(static_cast<unsigned>(time(nullptr)));
    ApplyGlobalVol();
    RenderWindow window(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Leaving the Earth");
    showIntro(window);
    window.setFramerateLimit(120);

    while (window.isOpen()) {
        menu(window);
    }

    return 0;
}

void mainGame(RenderWindow& window)
{
    GameDay gameDay;
    mainGame(window, gameDay);
}