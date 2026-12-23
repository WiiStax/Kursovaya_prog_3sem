#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <fstream>
#include <random>
#include <algorithm>
#include <optional>
#include <cmath>
#include <iostream>

constexpr unsigned int WINDOW_W = 1000;
constexpr unsigned int WINDOW_H = 800;
constexpr int PLAYER_MAX_LIVES = 5;
const std::string HIGHSCORE_FILE = "highscore.txt";

sf::Texture createCreatureTexture(const std::vector<std::string>& pattern, sf::Color color, unsigned int scale) {
    unsigned int h = static_cast<unsigned int>(pattern.size());
    unsigned int w = static_cast<unsigned int>(pattern[0].size());
    sf::Image img({w * scale, h * scale}, sf::Color::Transparent);

    for (unsigned int y = 0; y < h; ++y) {
        for (unsigned int x = 0; x < w; ++x) {
            if (pattern[y][x] == '#') {
                for (unsigned int dy = 0; dy < scale; ++dy) {
                    for (unsigned int dx = 0; dx < scale; ++dx) {
                        img.setPixel({x * scale + dx, y * scale + dy}, color);
                    }
                }
            }
        }
    }
    sf::Texture tex;
    (void)tex.loadFromImage(img);
    tex.setSmooth(false);
    return tex;
}

sf::Texture createButtonTexture(unsigned int w, unsigned int h, sf::Color fill, sf::Color border) {
    sf::Image img({w, h}, fill);
    for (unsigned int x = 0; x < w; ++x) {
        for (unsigned int t = 0; t < 3; ++t) {
            img.setPixel({x, t}, border);
            img.setPixel({x, h - 1 - t}, border);
        }
    }
    for (unsigned int y = 0; y < h; ++y) {
        for (unsigned int t = 0; t < 3; ++t) {
            img.setPixel({t, y}, border);
            img.setPixel({w - 1 - t, y}, border);
        }
    }
    sf::Texture tex;
    (void)tex.loadFromImage(img);
    return tex;
}

struct Bullet {
    sf::RectangleShape shape;
    float velocityY;
    bool fromPlayer;
    bool alive = true;

    Bullet(sf::Vector2f pos, float velY, bool playerBullet): velocityY(velY), fromPlayer(playerBullet) {
        shape.setSize({4.f, 12.f});
        shape.setFillColor(playerBullet ? sf::Color::Green : sf::Color::Yellow);
        shape.setOrigin({2.f, 6.f});
        shape.setPosition(pos);
    }

    void update(float dt) {
        shape.move({0.f, velocityY * dt});
        if (shape.getPosition().y < -20.f || shape.getPosition().y > WINDOW_H + 20.f) {
            alive = false;
        }
    }
};

struct Alien {
    sf::Sprite sprite;
    int points;
    bool alive = true;

    Alien(const sf::Texture& tex, sf::Vector2f pos, int pts): sprite(tex), points(pts) {
        sf::Vector2u size = tex.getSize();
        sprite.setOrigin({size.x / 2.f, size.y / 2.f});
        sprite.setPosition(pos);
    }
};

struct House {
    sf::Sprite sprite;
    int hp = 8;
    const std::vector<sf::Texture>* damageTextures;

    House(const std::vector<sf::Texture>& textures, sf::Vector2f pos): sprite(textures[0]), damageTextures(&textures) {
        sf::Vector2u size = textures[0].getSize();
        sprite.setOrigin({size.x / 2.f, size.y / 2.f});
        sprite.setPosition(pos);
    }

    void takeDamage() {
        if (hp > 0) {
            hp--;
            if (hp > 0) {
                int idx = 8 - hp;
                sprite.setTexture((*damageTextures)[idx]);
            }
        }
    }

    bool isAlive() {
        return hp > 0;
    }
};

struct Button {
    sf::Sprite sprite;
    sf::Text label;

    Button(const sf::Texture& tex, const sf::Font& font, const std::string& text, sf::Vector2f pos): sprite(tex), label(font, text, 24) {
        sf::Vector2u size = tex.getSize();
        sprite.setOrigin({size.x / 2.f, size.y / 2.f});
        sprite.setPosition(pos);

        label.setFillColor(sf::Color::White);
        sf::FloatRect bounds = label.getLocalBounds();
        label.setOrigin({bounds.position.x + bounds.size.x / 2.f, bounds.position.y + bounds.size.y / 2.f});
        label.setPosition(pos);
    }

    bool contains(sf::Vector2f point) {
        return sprite.getGlobalBounds().contains(point);
    }

    void draw(sf::RenderWindow& window, sf::Vector2f mousePos) {
        if (contains(mousePos)) {
            sprite.setColor(sf::Color(200, 255, 200));
        } else {
            sprite.setColor(sf::Color::White);
        }
        window.draw(sprite);
        window.draw(label);
    }
};

enum class GameState {Menu, Playing, Paused, GameOver};

class SpaceInvadersGame {
private:
    sf::RenderWindow window;
    sf::Font font;
    GameState state = GameState::Menu;

    sf::Texture playerTex;
    sf::Texture alienTex10, alienTex20, alienTex30;
    std::vector<sf::Texture> houseTextures;
    sf::Texture btnTex;

    std::optional<sf::Sprite> playerSprite;
    float playerSpeed = 320.f;
    float playerShootCooldown = 0.f;
    int lives = PLAYER_MAX_LIVES;
    int score = 0;
    int highScore = 0;
    int wave = 1;

    std::vector<Alien> aliens;
    float alienDir = 1.f;
    float alienSpeed = 50.f;
    float alienShootTimer = 0.f;

    std::vector<House> houses;
    std::vector<Bullet> bullets;

    std::optional<Button> btnStart, btnExit, btnRetry, btnToMenu;

    std::mt19937 rng{std::random_device{}()};

    void loadFont() {
        const std::vector<std::string> fontPaths = {
            "C:/Windows/Fonts/arial.ttf",
            "C:/Windows/Fonts/consola.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/System/Library/Fonts/Supplemental/Arial.ttf",
            "arial.ttf"
        };
        for (const std::string& path : fontPaths) {
            if (font.openFromFile(path)) {
                return;
            }
        }
        std::cerr << "No font\n";
    }

    void loadHighScore() {
        std::ifstream in(HIGHSCORE_FILE);
        if (in.is_open()) {
            in >> highScore;
        }
    }

    void saveHighScore() {
        if (score > highScore) {
            highScore = score;
            std::ofstream out(HIGHSCORE_FILE);
            if (out.is_open()) {
                out << highScore;
            }
        }
    }

    void initTextures() {

        // Игрок
        playerTex = createCreatureTexture({
            "     #     ",
            "    ###    ",
            "    ###    ",
            " ######### ",
            "###########",
            "###########"
        }, sf::Color(80, 255, 80), 4);

        // Пришелец 30 очков
        alienTex30 = createCreatureTexture({
            "   ##   ",
            "  ####  ",
            " ###### ",
            "## ## ##",
            "########",
            "  #  #  ",
            " # ## # ",
            "# #  # #"
        }, sf::Color(255, 80, 255), 3);

        // Пришелец 20 очков
        alienTex20 = createCreatureTexture({
            "  #     #  ",
            "   #   #   ",
            "  #######  ",
            " ## ### ## ",
            "###########",
            "# ####### #",
            "# #     # #",
            "   ## ##   "
        }, sf::Color(80, 220, 255), 3);

        // Пришелец 10 очков
        alienTex10 = createCreatureTexture({
            "    ####    ",
            " ########## ",
            "############",
            "###  ##  ###",
            "############",
            "  ###  ###  ",
            " ##  ##  ## ",
            "##        ##"
        }, sf::Color(255, 160, 80), 3);

        // 8 степеней разрушения дома
        houseTextures.push_back(createCreatureTexture({
            "  ##########  ",
            " ############ ",
            "##############",
            "##############",
            "##############",
            "####      ####",
            "###        ###",
            "###        ###"
        }, sf::Color(100, 255, 120), 4));
        
        houseTextures.push_back(createCreatureTexture({
            "  ## #######  ",
            " ##### ###### ",
            "##############",
            "##############",
            "### ##########",
            "####      ####",
            "###        ###",
            "###        # #"
        }, sf::Color(100, 255, 120), 4));

        houseTextures.push_back(createCreatureTexture({
            "  ## #######  ",
            " ##### ### ## ",
            "#### ##### ###",
            "####### ### ##",
            "### ##### ####",
            "####      # ##",
            "##         ###",
            "###        # #"
        }, sf::Color(180, 255, 80), 4));

        houseTextures.push_back(createCreatureTexture({
            "  ## ## ####  ",
            " ##### ### ## ",
            "#### ##### ###",
            "## #### ### ##",
            "###  #### ####",
            "####      # ##",
            "##         ###",
            " ##        # #"
        }, sf::Color(180, 255, 80), 4));

        houseTextures.push_back(createCreatureTexture({
            "  #  #  ## #  ",
            " ### #   #  # ",
            "# ## ### # ## ",
            "## ##  ##  #  ",
            "# #  ###  ## #",
            "## #      #   ",
            "#          # #",
            " #         #  "
        }, sf::Color(255, 200, 60), 4));

        houseTextures.push_back(createCreatureTexture({
            "  #  #  ## #  ",
            " ##  #   #  # ",
            "#  # # # # ## ",
            "## ##  #   #  ",
            "# #  # #  ## #",
            "#  #      #   ",
            "#          # #",
            " #         #  "
        }, sf::Color(255, 200, 60), 4));

        houseTextures.push_back(createCreatureTexture({
            "  #  #   # #  ",
            " ##  #   #  # ",
            "#  # # # # ## ",
            "#  ##  #   #  ",
            "  #  # #  #  #",
            "#  #      #   ",
            "             #",
            " #            "
        }, sf::Color(255, 90, 60), 4));

        houseTextures.push_back(createCreatureTexture({
            "     #   #    ",
            "  #    #    # ",
            "#    #   #    ",
            "  #    #   #  ",
            "    #    #    ",
            "#  #          ",
            "            # ",
            " #            "
        }, sf::Color(255, 90, 60), 4));

        btnTex = createButtonTexture(240, 56, sf::Color(30, 50, 70), sf::Color(120, 220, 255));
    }

    void resetPlayerPosition() {
        playerSprite->setPosition({WINDOW_W / 2.f, WINDOW_H - 50.f});
        playerShootCooldown = 0.25f;
    }

    void spawnHouses() {
        houses.clear();
        const int count = 4;
        float spacing = WINDOW_W / static_cast<float>(count + 1);
        for (int i = 0; i < count; ++i) {
            houses.emplace_back(houseTextures, sf::Vector2f{spacing * (i + 1), WINDOW_H - 130.f});
        }
    }

    void spawnAliens() {
        aliens.clear();
        const int rows = 5;
        const int cols = 10;
        const float startX = 110.f;
        const float startY = 85.f;
        const float gapX = 62.f;
        const float gapY = 44.f;

        for (int r = 0; r < rows; ++r) {
            const sf::Texture* tex = &alienTex10;
            int pts = 10;
            if (r == 0) {
                tex = &alienTex30;
                pts = 30;
            } else if (r == 1 || r == 2) {
                tex = &alienTex20;
                pts = 20;
            }

            for (int c = 0; c < cols; ++c) {
                aliens.emplace_back(*tex, sf::Vector2f{startX + c * gapX, startY + r * gapY}, pts);
            }
        }
        alienDir = 1.f;
        alienSpeed = 55.f + (wave - 1) * 18.f;
        alienShootTimer = 0.8f;
    }

    void startNewGame() {
        score = 0;
        lives = PLAYER_MAX_LIVES;
        wave = 1;
        bullets.clear();
        spawnHouses();
        spawnAliens();
        resetPlayerPosition();
        state = GameState::Playing;
    }

    void restartWaveOnLifeLoss() {
        lives--;
        saveHighScore();
        if (lives <= 0) {
            state = GameState::GameOver;
            return;
        }
        bullets.clear();
        resetPlayerPosition();
    }

    void startNextWave() {
        wave++;
        bullets.clear();
        spawnAliens();
        resetPlayerPosition();
    }

    void handleEvents() {
        while (const std::optional<sf::Event> event = window.pollEvent()) {

            // Выход
            if (event->is<sf::Event::Closed>()) {
                saveHighScore();
                window.close();
            }

            // Пауза при потере фокуса окна
            if (event->is<sf::Event::FocusLost>()) {
                if (state == GameState::Playing) {
                    state = GameState::Paused;
                }
            }

            if (const sf::Event::KeyPressed* keyPressed = event->getIf<sf::Event::KeyPressed>()) {
                // Выход из паузы по Enter
                if (state == GameState::Paused && keyPressed->code == sf::Keyboard::Key::Enter) {
                    state = GameState::Playing;
                }
                // Стрельба
                if (state == GameState::Playing && keyPressed->code == sf::Keyboard::Key::Space) {
                    if (playerShootCooldown <= 0.f) {
                        sf::Vector2f p = playerSprite->getPosition();
                        bullets.emplace_back(sf::Vector2f{p.x, p.y - 18.f}, -520.f, true);
                        playerShootCooldown = 0.3f;
                    }
                }
            }

            if (const sf::Event::MouseButtonPressed* mouseBtn = event->getIf<sf::Event::MouseButtonPressed>()) {
                if (mouseBtn->button == sf::Mouse::Button::Left) {
                    sf::Vector2f mousePos = window.mapPixelToCoords(mouseBtn->position);
                    if (state == GameState::Menu) {
                        if (btnStart->contains(mousePos)) {
                            startNewGame();
                        } else if (btnExit->contains(mousePos)) {
                            saveHighScore();
                            window.close();
                        }
                    } else if (state == GameState::GameOver) {
                        if (btnRetry->contains(mousePos)) {
                            startNewGame();
                        } else if (btnToMenu->contains(mousePos)) {
                            state = GameState::Menu;
                        }
                    }
                }
            }
        }
    }

    void update(float dt) {
        if (state != GameState::Playing) return;

        // Управление игроком
        if (playerShootCooldown > 0.f) playerShootCooldown -= dt;
        float moveX = 0.f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) {
            moveX -= 1.f;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) {
            moveX += 1.f;
        }
        playerSprite->move({moveX * playerSpeed * dt, 0.f});
        sf::Vector2f pp = playerSprite->getPosition();
        pp.x = std::clamp(pp.x, 30.f, WINDOW_W - 30.f);
        playerSprite->setPosition(pp);

        // Движение пришельцев
        bool hitEdge = false;
        int aliveAliens = 0;
        for (Alien& a : aliens) {
            if (!a.alive) continue;
            aliveAliens++;
            a.sprite.move({alienDir * alienSpeed * dt, 0.f});
            float x = a.sprite.getPosition().x;
            if (x < 35.f || x > WINDOW_W - 35.f) {
                hitEdge = true;
            }
        }

        if (hitEdge) {
            alienDir *= -1.f;
            for (Alien& a : aliens) {
                if (!a.alive) continue;
                a.sprite.move({alienDir * 10.f, 22.f});
                if (a.sprite.getGlobalBounds().findIntersection(playerSprite->getGlobalBounds()).has_value() || a.sprite.getPosition().y >= WINDOW_H - 65.f) {
                    for (Alien& other : aliens) {
                        if (other.alive) {
                            other.sprite.move({0.f, -100.f});
                        }
                    }
                    restartWaveOnLifeLoss();
                    return;
                }
            }
        }


        // Новая волна при уничтожении всех пришельцев
        if (aliveAliens == 0) {
            startNextWave();
            return;
        }

        // Рандомная стрельба пришельцев
        alienShootTimer -= dt;
        if (alienShootTimer <= 0.f) {
            std::vector<Alien*> shooters;
            for (Alien& a : aliens) {
                if (a.alive) shooters.push_back(&a);
            }
            if (!shooters.empty()) {
                std::uniform_int_distribution<size_t> dist(0, shooters.size() - 1);
                sf::Vector2f pos = shooters[dist(rng)]->sprite.getPosition();
                bullets.emplace_back(sf::Vector2f{pos.x, pos.y + 16.f}, 260.f, false);
            }
            std::uniform_real_distribution<float> tDist(0.8f, 2.0f);
            alienShootTimer = tDist(rng);
        }

        // Обновление пуль и столкновений
        for (Bullet& b : bullets) {
            if (b.alive) b.update(dt);
        }

        // Столкновение пули с пулей
        for (size_t i = 0; i < bullets.size(); ++i) {
            if (!bullets[i].alive) continue;
            for (size_t j = i + 1; j < bullets.size(); ++j) {
                if (!bullets[j].alive) continue;
                if (bullets[i].fromPlayer != bullets[j].fromPlayer && bullets[i].shape.getGlobalBounds().findIntersection(bullets[j].shape.getGlobalBounds()).has_value()) {
                    bullets[i].alive = false;
                    bullets[j].alive = false;
                }
            }
        }

        // Столкновения пуль с объектами
        bool playerHit = false;
        for (Bullet& b : bullets) {
            if (!b.alive) continue;
            sf::FloatRect bBox = b.shape.getGlobalBounds();

            // С домами игрока
            for (House& h : houses) {
                if (h.isAlive() && bBox.findIntersection(h.sprite.getGlobalBounds()).has_value()) {
                    h.takeDamage();
                    b.alive = false;
                    break;
                }
            }
            if (!b.alive) continue;

            if (b.fromPlayer) {
                // Пуля игрока -> пришелец
                for (Alien& a : aliens) {
                    if (a.alive && bBox.findIntersection(a.sprite.getGlobalBounds()).has_value()) {
                        a.alive = false;
                        b.alive = false;
                        score += a.points;
                        saveHighScore();
                        break;
                    }
                }
            } else {
                // Пуля пришельца -> игрок
                if (bBox.findIntersection(playerSprite->getGlobalBounds()).has_value()) {
                    b.alive = false;
                    playerHit = true;
                    break;
                }
            }
        }

        // Удаление уничтоженных пуль
        bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return !b.alive; }), bullets.end());

        // Проверка проигрыша раунда (игрок подбит или все дома уничтожены)
        bool anyHouseAlive = false;
        for (House& h : houses) {
            if (h.isAlive()) {
                anyHouseAlive = true;
                break;
            }
        }

        if (playerHit || !anyHouseAlive) {
            restartWaveOnLifeLoss();
        }
    }

    void drawCenteredText(const std::string& str, int size, sf::Color color, float y) {
        sf::Text txt(font, str, size);
        txt.setFillColor(color);
        sf::FloatRect bounds = txt.getLocalBounds();
        txt.setOrigin({bounds.position.x + bounds.size.x / 2.f, bounds.position.y + bounds.size.y / 2.f});
        txt.setPosition({WINDOW_W / 2.f, y});
        window.draw(txt);
    }

    void render() {
        window.clear(sf::Color(12, 14, 24));
        sf::Vector2f mousePos = window.mapPixelToCoords(sf::Mouse::getPosition(window));

        if (state == GameState::Menu) {
            drawCenteredText("SPACE INVADERS", 52, sf::Color(80, 255, 120), 140.f);
            drawCenteredText("Best Score: " + std::to_string(highScore), 26, sf::Color::Yellow, 225.f);
            btnStart->draw(window, mousePos);
            btnExit->draw(window, mousePos);
        } else {
            // Отрисовка игрового поля
            for (House& h : houses) {
                if (h.isAlive()) window.draw(h.sprite);
            }
            for (Alien& a : aliens) {
                if (a.alive) window.draw(a.sprite);
            }
            for (Bullet& b : bullets) {
                if (b.alive) window.draw(b.shape);
            }
            window.draw(*playerSprite);

            // HUD
            sf::Text hudScore(font, "Score: " + std::to_string(score), 20);
            hudScore.setPosition({16.f, 10.f});
            window.draw(hudScore);

            sf::Text hudWave(font, "Wave: " + std::to_string(wave), 20);
            hudWave.setPosition({WINDOW_W / 2.f - 40.f, 10.f});
            window.draw(hudWave);

            sf::Text hudLives(font, "Lives: " + std::to_string(lives), 20);
            hudLives.setFillColor(sf::Color(100, 255, 100));
            hudLives.setPosition({WINDOW_W - 110.f, 10.f});
            window.draw(hudLives);

            if (state == GameState::Paused) {
                sf::RectangleShape overlay({static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H)});
                overlay.setFillColor(sf::Color(0, 0, 0, 170));
                window.draw(overlay);

                drawCenteredText("PAUSED", 46, sf::Color::Yellow, 240.f);
                drawCenteredText("Press ENTER to resume", 24, sf::Color::White, 310.f);
            } else if (state == GameState::GameOver) {
                sf::RectangleShape overlay({static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H)});
                overlay.setFillColor(sf::Color(0, 0, 0, 190));
                window.draw(overlay);

                drawCenteredText("GAME OVER", 48, sf::Color(255, 80, 80), 150.f);
                drawCenteredText("Score: " + std::to_string(score), 28, sf::Color::White, 220.f);
                drawCenteredText("Best Score: " + std::to_string(highScore), 28, sf::Color::Yellow, 265.f);
                btnRetry->draw(window, mousePos);
                btnToMenu->draw(window, mousePos);
            }
        }

        window.display();
    }

public:
    SpaceInvadersGame(): window(sf::VideoMode({WINDOW_W, WINDOW_H}), "Space Invaders", sf::Style::Titlebar | sf::Style::Close) {
        window.setFramerateLimit(60);
        loadFont();
        loadHighScore();
        initTextures();

        playerSprite.emplace(playerTex);
        sf::Vector2u pSize = playerTex.getSize();
        playerSprite->setOrigin({pSize.x / 2.f, pSize.y / 2.f});

        btnStart.emplace(btnTex, font, "Start", sf::Vector2f{WINDOW_W / 2.f, 320.f});
        btnExit.emplace(btnTex, font, "Exit", sf::Vector2f{WINDOW_W / 2.f, 400.f});

        btnRetry.emplace(btnTex, font, "Play Again", sf::Vector2f{WINDOW_W / 2.f, 350.f});
        btnToMenu.emplace(btnTex, font, "Main Menu", sf::Vector2f{WINDOW_W / 2.f, 430.f});
    }

    void run() {
        sf::Clock clock;
        while (window.isOpen()) {
            float dt = std::min(clock.restart().asSeconds(), 0.05f);
            handleEvents();
            update(dt);
            render();
        }
    }
};

int main() {
    SpaceInvadersGame game;
    game.run();
    return 0;
}
