#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <chrono>
#include <algorithm>
#include <cctype>

using namespace std;

// ==================== 1. НАИВНЫЙ ПОИСК ====================
// Просто проверяем каждую позицию текста, совпадает ли там подстрока.
// Худший случай O(n*m), зато очень просто.
vector<int> naiveSearch(const string& text, const string& pat) {
    vector<int> res;
    int n = (int)text.size();
    int m = (int)pat.size();
    if (m == 0 || m > n) return res;

    for (int i = 0; i <= n - m; ++i) {
        int j = 0;
        while (j < m && text[i + j] == pat[j]) ++j;
        if (j == m) res.push_back(i);
    }
    return res;
}

// ==================== 2. KMP ====================
// Строим префикс-функцию для образца, потом идём по тексту
// и при несовпадении откатываемся по образцу, а не по тексту.
vector<int> buildPrefix(const string& p) {
    int m = (int)p.size();
    vector<int> pi(m, 0);
    for (int i = 1, j = 0; i < m; ++i) {
        while (j > 0 && p[i] != p[j]) j = pi[j - 1];
        if (p[i] == p[j]) ++j;
        pi[i] = j;
    }
    return pi;
}

vector<int> kmpSearch(const string& text, const string& pat) {
    vector<int> res;
    if (pat.empty()) return res;
    vector<int> pi = buildPrefix(pat);
    int m = (int)pat.size();
    for (int i = 0, j = 0; i < (int)text.size(); ++i) {
        while (j > 0 && text[i] != pat[j]) j = pi[j - 1];
        if (text[i] == pat[j]) ++j;
        if (j == m) {
            res.push_back(i - m + 1);
            j = pi[j - 1];
        }
    }
    return res;
}

// ==================== 3. БОР (TRIE) ====================
// Классический бор: узел хранит переходы по символам и флаг "конец слова".
// Поиск всех вхождений: идём по тексту, на каждом шаге пробуем
// спуститься по бору; если дошли до конца образца — нашли вхождение.
struct TrieNode {
    map<char, unique_ptr<TrieNode>> next;
    bool terminal = false;
};

class Trie {
public:
    Trie() : root(make_unique<TrieNode>()) {}

    void insert(const string& word) {
        TrieNode* cur = root.get();
        for (char c : word) {
            if (!cur->next.count(c))
                cur->next[c] = make_unique<TrieNode>();
            cur = cur->next[c].get();
        }
        cur->terminal = true;
    }

    // Все позиции, где образец начинается в тексте.
    // Для каждой стартовой позиции спускаемся по бору не дольше длины образца.
    vector<int> searchAll(const string& text) const {
        vector<int> res;
        int n = (int)text.size();
        for (int i = 0; i < n; ++i) {
            const TrieNode* cur = root.get();
            for (int j = i; j < n; ++j) {
                auto it = cur->next.find(text[j]);
                if (it == cur->next.end()) break;
                cur = it->second.get();
                if (cur->terminal) {
                    // длина совпавшего образца = j - i + 1, но образец у нас один,
                    // поэтому проверяем через сохранённую длину
                    res.push_back(i);
                    break; // у нас один образец, дальше по этой позиции не нужно
                }
            }
        }
        return res;
    }

    // Для удобства: запомним длину единственного образца
    void setPatternLength(int len) { patternLen = len; }
    int getPatternLength() const { return patternLen; }

private:
    unique_ptr<TrieNode> root;
    int patternLen = 0;
};

vector<int> trieSearch(const string& text, const string& pat) {
    if (pat.empty()) return {};
    Trie trie;
    trie.insert(pat);
    trie.setPatternLength((int)pat.size());
    return trie.searchAll(text);
}

// ==================== ЧТЕНИЕ ФАЙЛА ====================
string readFile(const string& name) {
    ifstream f(name);
    if (!f.is_open()) {
        cerr << "Ошибка: не удалось открыть файл " << name << "\n";
        return "";
    }
    string s((istreambuf_iterator<char>(f)), istreambuf_iterator<char>());
    return s;
}

// ==================== ВЫБОР АЛГОРИТМА ====================
enum class Algo { Naive, KMP, Trie };

string algoName(Algo a) {
    switch (a) {
        case Algo::Naive: return "naive";
        case Algo::KMP:   return "kmp";
        case Algo::Trie:  return "trie";
    }
    return "?";
}

vector<int> runAlgo(Algo a, const string& text, const string& pat) {
    switch (a) {
        case Algo::Naive: return naiveSearch(text, pat);
        case Algo::KMP:   return kmpSearch(text, pat);
        case Algo::Trie:  return trieSearch(text, pat);
    }
    return {};
}

// Замер времени в микросекундах
long long timeUs(Algo a, const string& text, const string& pat, vector<int>& out) {
    auto t1 = chrono::high_resolution_clock::now();
    out = runAlgo(a, text, pat);
    auto t2 = chrono::high_resolution_clock::now();
    return chrono::duration_cast<chrono::microseconds>(t2 - t1).count();
}

// ==================== ИНТЕРФЕЙС ====================
int main() {
    string text;
    string pattern;
    bool loaded = false;
    Algo current = Algo::KMP;

    cout << "=== Лабораторная работа №4: поиск подстроки ===\n";
    cout << "Команды:\n";
    cout << "  load <file>          - загрузить текст из файла\n";
    cout << "  set <подстрока>      - задать искомую подстроку\n";
    cout << "  algo naive|kmp|trie  - выбрать алгоритм (по умолчанию kmp)\n";
    cout << "  run                  - выполнить поиск выбранным алгоритмом\n";
    cout << "  bench                - прогнать все три алгоритма и вывести таблицу\n";
    cout << "  save <file>          - сохранить результаты последнего run в файл\n";
    cout << "  exit                 - выход\n";

    vector<int> lastResult;
    Algo lastAlgo = Algo::KMP;

    string cmd;
    while (true) {
        cout << "> ";
        if (!(cin >> cmd)) break;

        if (cmd == "exit") {
            cout << "Выход.\n";
            break;
        }
        else if (cmd == "load") {
            string fname; cin >> fname;
            text = readFile(fname);
            if (!text.empty()) {
                loaded = true;
                cout << "Загружено " << text.size() << " символов из " << fname << "\n";
            }
        }
        else if (cmd == "set") {
            cin >> pattern;
            cout << "Подстрока: \"" << pattern << "\" (длина " << pattern.size() << ")\n";
        }
        else if (cmd == "algo") {
            string a; cin >> a;
            if (a == "naive") current = Algo::Naive;
            else if (a == "kmp") current = Algo::KMP;
            else if (a == "trie") current = Algo::Trie;
            else { cout << "Неизвестный алгоритм. Доступно: naive, kmp, trie\n"; continue; }
            cout << "Выбран алгоритм: " << algoName(current) << "\n";
        }
        else if (cmd == "run") {
            if (!loaded)        { cout << "Сначала загрузите файл (load <file>)\n"; continue; }
            if (pattern.empty()) { cout << "Сначала задайте подстроку (set <str>)\n"; continue; }

            vector<int> pos;
            long long us = timeUs(current, text, pattern, pos);
            lastResult = pos;
            lastAlgo = current;

            cout << "Алгоритм: " << algoName(current) << "\n";
            cout << "Найдено вхождений: " << pos.size() << "\n";
            for (size_t k = 0; k < pos.size(); ++k)
                cout << "  #" << k + 1 << " — позиция " << pos[k] << "\n";
            cout << "Время: " << us << " мкс\n";
        }
        else if (cmd == "bench") {
            if (!loaded)        { cout << "Сначала загрузите файл (load <file>)\n"; continue; }
            if (pattern.empty()) { cout << "Сначала задайте подстроку (set <str>)\n"; continue; }

            cout << "\n=== Сравнение алгоритмов (текст " << text.size()
                 << " знаков, образец \"" << pattern << "\") ===\n";
            cout << "алгоритм\tвхождений\tвремя, мкс\n";

            Algo all[] = { Algo::Naive, Algo::KMP, Algo::Trie };
            for (Algo a : all) {
                vector<int> pos;
                long long us = timeUs(a, text, pattern, pos);
                cout << algoName(a) << "\t\t" << pos.size() << "\t\t" << us << "\n";
            }
            cout << "=== конец таблицы ===\n\n";
        }
        else if (cmd == "save") {
            string fname; cin >> fname;
            ofstream f(fname);
            if (!f.is_open()) { cout << "Не удалось открыть " << fname << " для записи\n"; continue; }
            f << "Алгоритм: " << algoName(lastAlgo) << "\n";
            f << "Подстрока: " << pattern << "\n";
            f << "Вхождений: " << lastResult.size() << "\n";
            for (size_t k = 0; k < lastResult.size(); ++k)
                f << "  #" << k + 1 << " — позиция " << lastResult[k] << "\n";
            cout << "Результаты сохранены в " << fname << "\n";
        }
        else {
            cout << "Неизвестная команда. Доступно: load, set, algo, run, bench, save, exit\n";
        }
    }
    return 0;
}