#include "HashTable.h"
#include <iostream>
#include <sstream>
#include <string>
#include <cstdlib>
#include <chrono>
#include <windows.h>

// =====================================================================
//  Хранилище: до 8 именованных таблиц разных типов + активная таблица
// =====================================================================
struct NamedTable {
    enum Kind { NONE, INT, STR, ARR } kind;
    std::string name;

    HashTable<int>*         tInt;
    HashTable<std::string>* tStr;
    HashTable<IntArray>*    tArr;

    NamedTable() : kind(NONE), tInt(0), tStr(0), tArr(0) {}
    ~NamedTable() {
        delete tInt; tInt = 0;
        delete tStr; tStr = 0;
        delete tArr; tArr = 0;
    }
};

static const int MAX_TABLES = 8;

struct Manager {
    NamedTable tables[MAX_TABLES];
    int        count;
    int        active;     // индекс активной таблицы, -1 если нет

    Manager() : count(0), active(-1) {}

    NamedTable* find(const std::string& n) {
        for (int i = 0; i < count; ++i)
            if (tables[i].name == n) return &tables[i];
        return 0;
    }

    NamedTable* activeTable() {
        return (active >= 0 && active < count) ? &tables[active] : 0;
    }
};

// =====================================================================
//  Вспомогательное: парсинг массива из строки "1,2,3" или "[1,2,3]"
// =====================================================================
static IntArray parseIntArray(const std::string& s) {
    std::string t;
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] != '[' && s[i] != ']') t += s[i];

    if (t.empty()) return IntArray();

    int cnt = 1;
    for (size_t i = 0; i < t.size(); ++i) if (t[i] == ',') cnt++;

    int* buf = new int[cnt];
    std::stringstream ss(t);
    std::string tok;
    int k = 0;
    while (std::getline(ss, tok, ',')) {
        buf[k++] = std::atoi(tok.c_str());
    }
    IntArray a(buf, k);
    delete[] buf;
    return a;
}

// =====================================================================
//  Анализ коллизий и скорости (п.3 и п.4 лабы)
// =====================================================================
static void runAnalysis() {
    std::cout << "\n========== АНАЛИЗ КОЛЛИЗИЙ ==========\n";
    const int CAP = 1024;
    const int N   = 700;

    // --- int ---
    std::cout << "\n--- int: коллизии по 3 хэш-функциям (cap=" << CAP
              << ", n=" << N << ") ---\n";
    for (int fn = 0; fn < 3; ++fn) {
        HashTable<int> t("t", CAP, fn, CHAINING);
        for (int i = 0; i < N; ++i) t.add(i * 37);   // нарочно «похожие»
        std::cout << "  fn=" << fn
                  << "  collisions=" << t.getCollisions() << "\n";
    }

    // --- string ---
    std::cout << "\n--- string: коллизии (cap=" << CAP << ", n=" << N << ") ---\n";
    for (int fn = 0; fn < 3; ++fn) {
        HashTable<std::string> t("t", CAP, fn, CHAINING);
        for (int i = 0; i < N; ++i) {
            char buf[32];
            std::sprintf(buf, "key_%d", i);
            t.add(std::string(buf));
        }
        std::cout << "  fn=" << fn
                  << "  collisions=" << t.getCollisions() << "\n";
    }

    // --- int[] ---
    std::cout << "\n--- int[]: коллизии (cap=" << CAP << ", n=" << N << ") ---\n";
    for (int fn = 0; fn < 3; ++fn) {
        HashTable<IntArray> t("t", CAP, fn, CHAINING);
        for (int i = 0; i < N; ++i) {
            int a[3] = { i, i % 10, i % 100 };
            t.add(IntArray(a, 3));
        }
        std::cout << "  fn=" << fn
                  << "  collisions=" << t.getCollisions() << "\n";
    }

    // =========== Скорость поиска: chaining vs open addressing ===========
    std::cout << "\n========== АНАЛИЗ СКОРОСТИ ПОИСКА ==========\n";
    const int BIG = 5000;
    const int QUERIES = 20000;

    for (int method = 0; method < 2; ++method) {
        CollisionMethod m = (method == 0) ? CHAINING : OPEN_ADDRESSING;
        std::cout << "\n--- метод: "
                  << (method == 0 ? "chaining" : "open addressing")
                  << " (n=" << BIG << ", queries=" << QUERIES << ") ---\n";

        for (int fn = 0; fn < 3; ++fn) {
            HashTable<int> t("t", 8192, fn, m);
            for (int i = 0; i < BIG; ++i) t.add(i);

            // прогрев — чтобы метрики не смешивались
            t.resetMetrics();

            auto start = std::chrono::high_resolution_clock::now();
            long long totalProbes = 0;
            volatile int sink = 0;
            for (int i = 0; i < QUERIES; ++i) {
                int v = i % (BIG * 2);   // часть — заведомо отсутствующие
                if (t.isContains(v)) sink++;
                totalProbes += t.getProbes();
            }
            auto stop = std::chrono::high_resolution_clock::now();
            long long us =
                std::chrono::duration_cast<std::chrono::microseconds>
                    (stop - start).count();

            std::cout << "  fn=" << fn
                      << "  time=" << us << " us"
                      << "  avgProbes="
                      << (double)totalProbes / QUERIES
                      << "\n";
        }
    }
    std::cout << "\n==========================================\n";
}

// =====================================================================
//  main: REPL с командами
// =====================================================================
int main() {
    SetConsoleOutputCP(CP_UTF8);   // вывод в консоль в UTF-8
    Manager mgr;
    std::string line;

    std::cout << "Hash-table lab. Commands:\n"
              << "  create [int|str|int-arr] name [hashIdx 0..2] [chain|open] [capacity]\n"
              << "  use name                          -- выбрать активную таблицу\n"
              << "  add <data>\n"
              << "  isContains <data>\n"
              << "  getHash <data>\n"
              << "  getData <hash>\n"
              << "  deleteData <data>\n"
              << "  size\n"
              << "  isEmpty\n"
              << "  clear [name]\n"
              << "  print [name]\n"
              << "  analyze\n"
              << "  exit\n";

    while (true) {
        std::cout << "\n> ";
        if (!std::getline(std::cin, line)) break;
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string cmd; ss >> cmd;
        if (cmd == "deletaData") cmd = "deleteData";

        if (cmd == "exit") break;

        if (cmd == "analyze") { runAnalysis(); continue; }

        // -------- create --------
        if (cmd == "create") {
            std::string type, name, methodStr = "chain";
            int hashIdx = 0, cap = 16;
            ss >> type >> name >> hashIdx >> methodStr >> cap;

            if (mgr.find(name)) {
                std::cout << "Table '" << name << "' already exists\n";
                continue;
            }
            if (mgr.count >= MAX_TABLES) {
                std::cout << "Too many tables\n";
                continue;
            }

            CollisionMethod m = (methodStr == "open")
                                ? OPEN_ADDRESSING : CHAINING;

            NamedTable& nt = mgr.tables[mgr.count];
            nt.name = name;

            if (type == "int") {
                nt.tInt = new HashTable<int>(name, cap, hashIdx, m);
                nt.kind = NamedTable::INT;
            } else if (type == "str") {
                nt.tStr = new HashTable<std::string>(name, cap, hashIdx, m);
                nt.kind = NamedTable::STR;
            } else if (type == "int-arr") {
                nt.tArr = new HashTable<IntArray>(name, cap, hashIdx, m);
                nt.kind = NamedTable::ARR;
            } else {
                std::cout << "Unknown type: " << type << "\n";
                continue;
            }
            mgr.active = mgr.count;
            mgr.count++;
            std::cout << "Created '" << name << "' (active)\n";
            continue;
        }

        // -------- use --------
        if (cmd == "use") {
            std::string name; ss >> name;
            bool found = false;
            for (int i = 0; i < mgr.count; ++i) {
                if (mgr.tables[i].name == name) {
                    mgr.active = i;
                    std::cout << "Active = '" << name << "'\n";
                    found = true;
                    break;
                }
            }
            if (!found) {
            std::cout << "No such table\n";
            }
            continue;
        }

        // -------- Команды, работающие с таблицей (active или с именем) --------
        // Общий помощник: получить указатель на нужную таблицу.
        NamedTable* target = 0;

        // --- Обработка clear / print ---
        if (cmd == "clear" || cmd == "print") {
            std::string nm;
            std::getline(ss, nm);
            size_t p = 0;
            while (p < nm.size() && nm[p] == ' ') p++;
            nm = nm.substr(p);

            // 1) Без имени или с "*" — действуем на ВСЕ таблицы (по ТЗ)
            if (nm.empty() || nm == "*") {
                if (mgr.count == 0) {
                    std::cout << "No tables\n";
                    continue;
                }
                for (int i = 0; i < mgr.count; ++i) {
                    NamedTable& t = mgr.tables[i];
                    if (cmd == "clear") {
                        if      (t.kind == NamedTable::INT) t.tInt->clear();
                        else if (t.kind == NamedTable::STR) t.tStr->clear();
                        else if (t.kind == NamedTable::ARR) t.tArr->clear();
                    } else { // print
                        if      (t.kind == NamedTable::INT) t.tInt->print();
                        else if (t.kind == NamedTable::STR) t.tStr->print();
                        else if (t.kind == NamedTable::ARR) t.tArr->print();
                        if (i + 1 < mgr.count) std::cout << "\n"; // отступ между таблицами
                    }
                }
                if (cmd == "clear") std::cout << "All tables cleared\n";
                continue;
            }

            // 2) С именем — ищем конкретную таблицу
            target = mgr.find(nm);
            if (!target) {
                std::cout << "No such table\n";
                continue;
            }
            // Для clear по имени сразу очищаем и выходим
            if (cmd == "clear") {
                if      (target->kind == NamedTable::INT) target->tInt->clear();
                else if (target->kind == NamedTable::STR) target->tStr->clear();
                else if (target->kind == NamedTable::ARR) target->tArr->clear();
                std::cout << "Cleared '" << target->name << "'\n";
                continue;
            }
            // Для print по имени — печатаем и выходим
            if (cmd == "print") {
                if      (target->kind == NamedTable::INT) target->tInt->print();
                else if (target->kind == NamedTable::STR) target->tStr->print();
                else if (target->kind == NamedTable::ARR) target->tArr->print();
                continue;
            }
        } else {
            target = mgr.activeTable();
            if (!target) { std::cout << "No active table\n"; continue; }
        }

        // ---- общий остаток строки (данные для add/isContains/...) ----
        std::string rest;
        std::getline(ss, rest);
        size_t p = 0;
        while (p < rest.size() && rest[p] == ' ') p++;
        rest = rest.substr(p);

        // ---- операции с данными ----
        if (cmd == "add" || cmd == "isContains" ||
            cmd == "getHash" || cmd == "deleteData") {
            if (target->kind == NamedTable::INT) {
                int v = std::atoi(rest.c_str());
                if      (cmd == "add")        target->tInt->add(v);
                else if (cmd == "isContains") std::cout << (target->tInt->isContains(v) ? "true" : "false") << "\n";
                else if (cmd == "getHash")    std::cout << target->tInt->getHash(v) << "\n";
                else                          target->tInt->deleteData(v);
            } else if (target->kind == NamedTable::STR) {
                if      (cmd == "add")        target->tStr->add(rest);
                else if (cmd == "isContains") std::cout << (target->tStr->isContains(rest) ? "true" : "false") << "\n";
                else if (cmd == "getHash")    std::cout << target->tStr->getHash(rest) << "\n";
                else                          target->tStr->deleteData(rest);
            } else {
                IntArray a = parseIntArray(rest);
                if      (cmd == "add")        target->tArr->add(a);
                else if (cmd == "isContains") std::cout << (target->tArr->isContains(a) ? "true" : "false") << "\n";
                else if (cmd == "getHash")    std::cout << target->tArr->getHash(a) << "\n";
                else                          target->tArr->deleteData(a);
            }
            continue;
        }

        if (cmd == "getData") {
            int h = std::atoi(rest.c_str());
            if      (target->kind == NamedTable::INT) std::cout << target->tInt->getData(h) << "\n";
            else if (target->kind == NamedTable::STR) std::cout << target->tStr->getData(h) << "\n";
            else                                      std::cout << target->tArr->getData(h) << "\n";
            continue;
        }

        if (cmd == "size") {
            if      (target->kind == NamedTable::INT) std::cout << target->tInt->size() << "\n";
            else if (target->kind == NamedTable::STR) std::cout << target->tStr->size() << "\n";
            else                                      std::cout << target->tArr->size() << "\n";
            continue;
        }

        if (cmd == "isEmpty") {
            bool e = (target->kind == NamedTable::INT) ? target->tInt->isEmpty()
                   : (target->kind == NamedTable::STR) ? target->tStr->isEmpty()
                   : target->tArr->isEmpty();
            std::cout << (e ? "true" : "false") << "\n";
            continue;
        }

        
        std::cout << "Unknown command: " << cmd << "\n";
    }

    return 0;
}