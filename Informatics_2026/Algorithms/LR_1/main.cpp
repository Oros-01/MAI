#ifdef _WIN32
#include <windows.h>   // только для русской кодировки в консоли Windows
#endif
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <chrono>

using namespace std;

const int MAX_N = 1000000;     // ограничение на размер массива
long long g_comparisons = 0;   // счётчик сравнений в последнем поиске

// ---------- Разбор целого числа ----------
// true только если вся строка - корректное число в пределах int.
// Буквы, мусор после числа и слишком большие числа дают false.
bool parseInt(const string& s, int& x) {
    try {
        size_t pos;
        x = stoi(s, &pos);
        return pos == s.size();
    } catch (...) {
        return false;
    }
}

// ---------- Линейный поиск: O(n) ----------
// Идём по массиву и сравниваем каждый элемент с ключом.
int linearSearch(const vector<int>& arr, int key) {
    g_comparisons = 0;
    for (int i = 0; i < (int)arr.size(); ++i) {
        ++g_comparisons;
        if (arr[i] == key) return i;
    }
    return -1;   // ключ не найден
}

// ---------- Бинарный поиск: O(log n), массив должен быть отсортирован ----------
int binarySearch(const vector<int>& arr, int key) {
    g_comparisons = 0;
    int left = 0, right = (int)arr.size() - 1;
    while (left <= right) {
        int m = left + (right - left) / 2;
        ++g_comparisons;
        if (arr[m] == key) return m;
        if (arr[m] < key) left = m + 1;   // ключ может быть только справа
        else right = m - 1;  // ключ может быть только слева
    }
    return -1;
}

// ---------- Сортировка вставками: O(n^2), лучший случай O(n) ----------
void insertionSort(vector<int>& arr) {
    for (int i = 1; i < (int)arr.size(); ++i) {
        int key = arr[i], j = i - 1;
        while (j >= 0 && arr[j] > key) { arr[j + 1] = arr[j]; --j; }
        arr[j + 1] = key;
    }
}

// ---------- Сортировка выбором: O(n^2) ----------
void selectionSort(vector<int>& arr) {
    int n = (int)arr.size();
    for (int i = 0; i < n - 1; ++i) {
        int mn = i;
        for (int j = i + 1; j < n; ++j)
            if (arr[j] < arr[mn]) mn = j;
        if (mn != i) swap(arr[i], arr[mn]);
    }
}

// ---------- Проверка отсортированности ----------
bool isSorted(const vector<int>& arr) {
    for (int i = 1; i < (int)arr.size(); ++i)
        if (arr[i - 1] > arr[i]) return false;
    return true;
}

// ---------- Вывод массива (для больших массивов только начало) ----------
void printArr(const vector<int>& arr) {
    if (arr.empty()) { cout << "Массив пуст\n"; return; }
    const size_t SHOW = 50;
    cout << "[";
    for (size_t i = 0; i < arr.size() && i < SHOW; ++i)
        cout << arr[i] << (i + 1 < arr.size() && i + 1 < SHOW ? ", " : "");
    if (arr.size() > SHOW) cout << ", ... (всего " << arr.size() << ")";
    cout << "]\n";
}

void runTests();

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    vector<int> arr;
    string algo = "linear";
    string cmd;

    while (true) {
        cout << "\n=== Лаба №1: Поиск ===\n"
             << "1 - ввод (консоль)\n"
             << "2 - ввод (файл)\n"
             << "3 - алгоритм поиска (linear/binary)\n"
             << "4 - сортировка (insertion/selection)\n"
             << "5 - поиск ключа\n"
             << "6 - показать массив\n"
             << "7 - автотесты\n"
             << "exit - выход\n> ";
        if (!getline(cin, cmd)) break;
        if (cmd == "exit") break;

        if (cmd == "1") {
            string line;
            int n;
            cout << "N = ";
            getline(cin, line);
            if (!parseInt(line, n) || n < 0 || n > MAX_N) {
                cout << "Ошибка: N - целое число от 0 до " << MAX_N << "\n";
                continue;
            }
            cout << "Элементы: ";
            getline(cin, line);
            istringstream ss(line);
            vector<int> tmp(n);
            string tok;
            bool ok = true;
            for (int i = 0; i < n && ok; ++i)
                ok = (ss >> tok) && parseInt(tok, tmp[i]);
            if (!ok || (ss >> tok)) {      // не число, не хватает или лишние
                cout << "Ошибка: нужно ввести " << n << " целых чисел через пробел\n";
                continue;                  // старый массив остаётся без изменений
            }
            arr = move(tmp);
            cout << "Загружено " << n << " элементов\n";
        }
        else if (cmd == "2") {
            string path;
            cout << "Файл: ";
            getline(cin, path);
            ifstream f(path);
            if (!f) { cout << "Ошибка файла: не удалось открыть\n"; continue; }
            string tok;
            int n;
            if (!(f >> tok) || !parseInt(tok, n) || n < 0 || n > MAX_N) {
                cout << "Ошибка файла: первое число N должно быть от 0 до " << MAX_N << "\n";
                continue;
            }
            vector<int> tmp(n);
            bool ok = true;
            for (int i = 0; i < n && ok; ++i)
                ok = (f >> tok) && parseInt(tok, tmp[i]);
            if (!ok) {
                cout << "Ошибка файла: ожидалось " << n << " целых чисел\n";
                continue;
            }
            arr = move(tmp);
            cout << "Загружено " << n << " элементов\n";
        }
        else if (cmd == "3") {
            string s;
            cout << "linear / binary: ";
            getline(cin, s);
            if (s == "linear" || s == "binary") { algo = s; cout << "Выбран: " << algo << "\n"; }
            else cout << "нет такой, остаётся: " << algo << "\n";
        }
        else if (cmd == "4") {
            if (arr.empty()) { cout << "Массив пуст\n"; continue; }
            string s;
            cout << "insertion / selection: ";
            getline(cin, s);
            if (s != "insertion" && s != "selection") { cout << "нет такой\n"; continue; }
            auto t0 = chrono::high_resolution_clock::now();
            if (s == "insertion") insertionSort(arr);
            else                  selectionSort(arr);
            auto t1 = chrono::high_resolution_clock::now();
            cout << "Готово за "
                 << chrono::duration_cast<chrono::microseconds>(t1 - t0).count()
                 << " мкс\n";
            printArr(arr);
        }
        else if (cmd == "5") {
            if (arr.empty()) { cout << "Массив пуст\n"; continue; }
            string line;
            int key;
            cout << "Ключ: ";
            getline(cin, line);
            if (!parseInt(line, key)) { cout << "Ошибка: ключ - целое число\n"; continue; }

            if (algo == "binary" && !isSorted(arr)) {
                cout << "ОШИБКА: массив не отсортирован. "
                     << "Отсортировать? (insertion/selection/no): ";
                string s;
                getline(cin, s);
                if (s == "insertion") insertionSort(arr);
                else if (s == "selection") selectionSort(arr);
                else { cout << "Поиск отменён\n"; continue; }
                printArr(arr);
            }

            auto t0 = chrono::high_resolution_clock::now();
            int idx = (algo == "binary") ? binarySearch(arr, key)
                                         : linearSearch(arr, key);
            auto t1 = chrono::high_resolution_clock::now();
            long long ns = chrono::duration_cast<chrono::nanoseconds>(t1 - t0).count();

            cout << (idx == -1 ? "Не найдено" : "Найдено, индекс = " + to_string(idx))
                 << " (" << ns << " нс)\n";
            cout << "Сравнений: " << g_comparisons << "\n";
        }
        else if (cmd == "6") {
            printArr(arr);
        }
        else if (cmd == "7") {
            runTests();
        }
        else {
            cout << "Неизвестная команда\n";
        }
    }
    cout << "Выход.\n";
    return 0;
}


// ---------- Автотесты: N = 100, 500, 1000 (команда 7 в меню) ----------
void runTests() {
    int bad = 0;
    auto rep = [&](const string& name, bool ok, const string& info) {
        cout << (ok ? "PASS " : "FAIL ") << name << ": " << info << "\n";
        if (!ok) ++bad;
    };
    for (int n : {100, 500, 1000}) {
        vector<int> sorted(n), rnd(n);
        for (int i = 0; i < n; ++i) { sorted[i] = i * 2; rnd[i] = rand() % 100000; }
        int lim = 0;                                   // floor(log2 n) + 1
        for (int m = n; m > 0; m /= 2) ++lim;

        // линейный поиск: первый / последний / нет
        linearSearch(sorted, sorted[0]);     long long c1 = g_comparisons;
        linearSearch(sorted, sorted[n - 1]); long long c2 = g_comparisons;
        int r = linearSearch(sorted, -1);    long long c3 = g_comparisons;
        rep("linear N=" + to_string(n), c1 == 1 && c2 == n && c3 == n && r == -1,
            "сравнений " + to_string(c1) + " / " + to_string(c2) + " / " + to_string(c3));

        // бинарный поиск: находим каждый элемент, ключа нет
        long long mx = 0; bool ok = true;
        for (int i = 0; i < n; ++i) {
            ok = ok && binarySearch(sorted, sorted[i]) == i;
            mx = max(mx, g_comparisons);
        }
        ok = ok && binarySearch(sorted, 1) == -1 && g_comparisons <= lim;
        rep("binary N=" + to_string(n), ok && mx <= lim,
            "макс. сравнений " + to_string(mx) + " (предел " + to_string(lim) + ")");

        // сортировки на случайном массиве
        for (string name : {"insertion", "selection"}) {
            vector<int> a = rnd;
            auto t0 = chrono::high_resolution_clock::now();
            if (name == "insertion") insertionSort(a); else selectionSort(a);
            auto t1 = chrono::high_resolution_clock::now();
            long long us = chrono::duration_cast<chrono::microseconds>(t1 - t0).count();
            rep(name + " N=" + to_string(n), isSorted(a), to_string(us) + " мкс");
        }
    }
    cout << (bad == 0 ? "Все тесты пройдены\n" : "Есть ошибки: " + to_string(bad) + "\n");
}

/*
==================== РАСЧЁТ СЛОЖНОСТИ ====================
n - количество элементов массива. Считаем сравнения и присваивания.

1) Линейный поиск
   Цикл от 0 до n-1, внутри одно сравнение arr[i] == key.
   Лучший случай: ключ первый, 1 сравнение  -> O(1)
   Худший случай: ключ последний или его нет, n сравнений -> O(n)
   Средний случай: (1+2+...+n)/n = (n+1)/2 -> O(n)
   Память: O(1)

2) Бинарный поиск (массив должен быть отсортирован)
   На каждом шаге область поиска делится пополам: n -> n/2 -> n/4 -> ... -> 1
   n / 2^k = 1  =>  k = log2(n) шагов, внутри шага O(1) операций.
   Лучший случай: ключ в середине -> O(1)
   Худший и средний случай: -> O(log n)
   Память: O(1)

3) Сортировка вставками
   Внешний цикл: n-1 раз. Внутренний сдвигает элементы больше key вправо.
   Лучший случай (уже отсортирован): внутренний цикл не работает,
       n-1 сравнений -> O(n)
   Худший случай (по убыванию): 1+2+...+(n-1) = n(n-1)/2 -> O(n^2)
   Средний случай: около n^2/4 сдвигов -> O(n^2)
   Память: O(1). Алгоритм устойчивый.

4) Сортировка выбором
   Для каждой позиции i ищется минимум среди оставшихся элементов:
   (n-1)+(n-2)+...+1 = n(n-1)/2 сравнений в любом случае
   -> лучший, средний и худший случай O(n^2).
   Обменов не больше n-1 -> O(n).
   Память: O(1). Алгоритм неустойчивый.

5) Вывод для программы
   Если массив не отсортирован и нужен бинарный поиск, то
   полная стоимость = сортировка O(n^2) + поиск O(log n).
   Для одного поиска линейный поиск O(n) быстрее.
   Сортировка окупается, когда поисков порядка n и больше.
*/