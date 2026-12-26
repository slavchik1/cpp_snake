#include <iostream>
#include <queue>
#include <string>
#include <random>
#include <unordered_map>
#include <vector>
#include <cmath>
#include <chrono>
#include <thread>
#include <stdexcept>
#include <cctype>
#include <algorithm>
#include <cstdlib>
using namespace std;


#ifdef _WIN32
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif


string _input_with_time(int time_ms) {
    using namespace chrono;
    
    if (time_ms <= 0)
        return "";
    
    string input;
    
    #ifndef _WIN32
        termios old_settings, new_settings;
        
        if (tcgetattr(STDIN_FILENO, &old_settings) != 0)
            throw runtime_error("Terminal unavailable");
        
        new_settings = old_settings;
        new_settings.c_lflag &= ~(ICANON | ECHO);
        new_settings.c_cc[VMIN] = 0;
        new_settings.c_cc[VTIME] = 0;
        
        if (tcsetattr(STDIN_FILENO, TCSANOW, &new_settings) != 0)
            throw runtime_error("Cannot configure terminal");
    #endif
    
    auto end = steady_clock::now() + milliseconds(time_ms);
    
    while (steady_clock::now() < end) {
        int c = -1;
        
        #ifdef _WIN32
            if (_kbhit()) {
                c = _getch();
                
                if (c == 0 || c == 224) {
                    _getch();
                    continue;
                }
            }
        #else
            unsigned char ch;
            
            if (read(STDIN_FILENO, &ch, 1) == 1)
                c = ch;
        #endif
        
        if (c == 8 || c == 127) {
            // Backspace
            if (!input.empty()) {
                input.pop_back();
                cout << "\b \b" << flush;
            }
        }
        else if (c >= 32) {
            input += static_cast<char>(c);
            cout << static_cast<char>(c) << flush;
        }
        
        if (c == -1)
            this_thread::sleep_for(milliseconds(1));
    }
    
    #ifndef _WIN32
        tcsetattr(STDIN_FILENO, TCSANOW, &old_settings);
    #endif
    
    cout << endl;
    return input;
}


enum class cell {
    empty,
    snake,
    apple,
    bomb,
    out_of_bounds
};


struct coords {
    int x, y;
    
    coords operator+(const coords& other) const {
        return {x + other.x, y + other.y};
    }
    
    coords operator-() const {
        return {-x, -y};
    }
    
    bool operator==(const coords& other) const = default;
};


const unordered_map<string, string> texts = {
    {"welcome", " ___         __       ___\n|     |   | |  | | / |\n|___  |___| |__| |/  |___\n    | |   | |  | |\\  |\n ___| |   | |  | | \\ |___\n ___   __          ___ \n|   | |  | |\\  /| |\n|  _  |__| | \\/ | |___\n| | | |  | |    | |\n|___| |  | |    | |___\n\nWelcome!\nControls (commands):\n\nWASD - move\nexit - exit\n\nPress Enter to continue\n\n"},
    {"over1", "    GAME OVER    \n\nSnake size: "},
    {"over2", "\n\nPress Enter to restart\n\n"},
    {"change_wh_err1", "Command change_width_height cannot accept "},
    {"change_wh_err2", " arguments. Only 1 or 2 are allowed."},
    {"victory", "    VICTORY    \n\nYou won!"},
    {"info1", "\nSnake size: "},
    {"info2", "\nTime for one step: "},
    {"info3", " s\n"},
    {"_decimal_separator", "."}
};


const int VICTORY_SCORE = -1,
WIDTH = 20,
HEIGHT = 20;


const unordered_map<cell, string> cell2str = {
    {cell::empty, "⬜️"},
    {cell::snake, "🟩"},
    {cell::apple, "🍎"},
    {cell::bomb, "💣"}
};


const unordered_map<string, coords> str2direction = {
    {"w", {0, -1}},
    {"s", {0, 1}},
    {"a", {-1, 0}},
    {"d", {1, 0}}
};


void _input_operations(string& s) {
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return tolower(c);
    });
    if (s == "exit")
        exit(0);
    cout << endl << "\033[2J\033[H";
}



string input() {
    string s;
    
    if (!getline(cin, s))
        exit(0);
    
    _input_operations(s);
    return s;
}


string input_with_time(int time_ms) {
    string s = _input_with_time(time_ms);
    _input_operations(s);
    return s;
}


cell field_save_get(const vector<vector<cell>>& field, coords c) {
    if (0 <= c.y && c.y < HEIGHT && 0 <= c.x && c.x < WIDTH)
        return field[c.y][c.x];
    return cell::out_of_bounds;
}


pair<int, int> n_apples_n_bombs(double snake_size) {
    int n_apples_base = ceil(pow(snake_size / 10.0, 1.4)),
    n_bombs_base = ceil(pow((snake_size + 3) / 10.0, 1.2));
    
    return {
        min(n_apples_base, WIDTH * HEIGHT - n_apples_base),
        min(n_bombs_base, WIDTH * HEIGHT - n_bombs_base)
    };
}


int game_speed_ms(double snake_size) {
    return (100000.0 / (2.2 * snake_size + 97.8));
}


void deflate(coords& c) {
    c.x = min(max(c.x, 0), WIDTH - 1);
    c.y = min(max(c.y, 0), HEIGHT - 1);
}


bool is_cell_in_area(const vector<vector<cell>>& field, coords c, int s, cell cell_to_look_for) {
    coords left_bottom = {c.x - s, c.y - s},
    right_top = {c.x + s, c.y + s};
    deflate(left_bottom);
    deflate(right_top);
    for (int x = left_bottom.x; x <= right_top.x; x++)
        for (int y = left_bottom.y; y <= right_top.y; y++)
            if (field[y][x] == cell_to_look_for)
                return true;
    return false;
}


int randint(int start, int end, mt19937& gen) {
    uniform_int_distribution<int> rand(start, end);
    return rand(gen);
}


int no_ending_zeros(int x) {
    while (x % 10 == 0) {
        x /= 10;
    }
    return x;
}


int game() {
    // Setting random
    
    random_device rd;
    mt19937 gen(rd());
    
    // Generating the field
    
    vector<vector<cell>> field(HEIGHT, vector<cell>(WIDTH, cell::empty));
    
    // Creating the snake
    
    queue<coords> snake;
    coords rand_coords = {randint(0, WIDTH - 1, gen), randint(0, HEIGHT - 1, gen)};
    snake.push(rand_coords);
    field[rand_coords.y][rand_coords.x] = cell::snake;
    
    vector<coords> bombs_coords;
    
    coords direction = str2direction.at("w");
    int apples_count = 0;
    
    while (true) {
        // Initialising variables
        
        pair<int, int> n_apples_and_n_bombs = n_apples_n_bombs(snake.size());
        int n_apples = n_apples_and_n_bombs.first,
        n_bombs = n_apples_and_n_bombs.second,
        game_speed = game_speed_ms(snake.size());
        
        // Generating objects
        
        if (apples_count == 0) {
            for (coords bomb_coord : bombs_coords)
                field[bomb_coord.y][bomb_coord.x] = cell::empty;
            
            bombs_coords.clear();
            
            vector<coords> empty_cells;
            for (int x = 0; x < WIDTH; x++)
                for (int y = 0; y < HEIGHT; y++)
                    if (field[y][x] == cell::empty)
                        empty_cells.push_back({x, y});
            
            int limit = min((int)empty_cells.size(), n_apples);
            for (int i = 0; i < limit; i++) {
                coords apple_coords = empty_cells[randint(0, empty_cells.size() - 1, gen)];
                field[apple_coords.y][apple_coords.x] = cell::apple;
                erase(empty_cells, apple_coords);
                apples_count++;
            }
            
            vector<coords> bombs_ok_cells;
            for (coords el : empty_cells)
                if (!is_cell_in_area(field, el, 2, cell::snake))
                    bombs_ok_cells.push_back(el);
            
            limit = min((int)bombs_ok_cells.size(), n_bombs);
            for (int i = 0; i < limit; i++) {
                coords bomb_coords = bombs_ok_cells[randint(0, bombs_ok_cells.size() - 1, gen)];
                bombs_coords.push_back(bomb_coords);
                field[bomb_coords.y][bomb_coords.x] = cell::bomb;
                erase(bombs_ok_cells, bomb_coords);
            }
        }
        
        // Draw the map
        
        for (auto row : field) {
            for (cell c : row) {
                cout << cell2str.at(c);
            }
            cout << '\n';
        }
        cout << texts.at("info1") << snake.size() << texts.at("info2") << game_speed / 1000 << texts.at("_decimal_separator") << game_speed % 1000 << texts.at("info3");
        
        // Input
        
        string key = input_with_time(game_speed);
        
        if (key == "w" || key == "s" || key == "a" || key == "d") {
            coords prev_direction = direction;
            direction = str2direction.at(key);
            if (snake.size() > 1 && direction == -prev_direction)
                direction = prev_direction;
        }
        
        // Moving the snake
        
        coords snake_next_cell_coords = snake.back() + direction;
        cell snake_next_cell = field_save_get(field, snake_next_cell_coords);
        
        if (snake_next_cell == cell::bomb || snake_next_cell == cell::out_of_bounds || (snake_next_cell == cell::snake && snake_next_cell_coords != snake.front()))
            return snake.size();
        
        if (snake_next_cell != cell::apple) {
            field[snake.front().y][snake.front().x] = cell::empty;
            snake.pop();
        } else
            apples_count--;
        
        snake.push(snake_next_cell_coords);
        field[snake_next_cell_coords.y][snake_next_cell_coords.x] = cell::snake;
        
        if (snake.size() == WIDTH * HEIGHT) {
            return VICTORY_SCORE;
        }
    }
}


int main() {
    // Welcoming
    
    cout << texts.at("welcome");
    input();
    
    // Game cycle
    
    while (true) {
        int score = game();
        if (score != VICTORY_SCORE)
            cout << texts.at("over1") << score << texts.at("over2");
        else
            cout << texts.at("victory");
        input();
    }
}
