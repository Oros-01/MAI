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
long long g_operations = 0;    // счётчик сравнений элементов (для анализа)

// ---------- Разбор целого числа ----------
// true только если вся строка - корректное число в пределах int.
bool parseInt(const string& s, int& x) {
    try {
        size_t pos;
        x = stoi(s, &pos); //string in int
        return pos == s.size(); //проверяем, что разобрана ВСЯ строка
    } catch (...) {
        return false;
    }
}

// ---------- Сортировка слиянием: O(n log n) всегда, память O(n) ----------
// Сливает две отсортированные части arr[left..mid] и arr[mid+1..right].
void merge(vector<int>& arr, int left, int mid, int right) {
    int n1 = mid - left + 1;
    int n2 = right - mid;
    vector<int> L(n1), R(n2);// временные копии частей
    for (int i = 0; i < n1; i++) L[i] = arr[left + i];
    for (int j = 0; j < n2; j++) R[j] = arr[mid + 1 + j];

    int i = 0, j = 0, k = left;
    while (i < n1 && j < n2) {
        g_operations++;
        if (L[i] <= R[j]) arr[k++] = L[i++];//делает сортировку устойчивой
        else              arr[k++] = R[j++];
    }
    while (i < n1) arr[k++] = L[i++];// остатки
    while (j < n2) arr[k++] = R[j++];
}

void mergeSort(vector<int>& arr, int left, int right) {
    if (left >= right) return;
    int mid = left + (right - left) / 2;
    mergeSort(arr, left, mid);
    mergeSort(arr, mid + 1, right);
    merge(arr, left, mid, right);
}

// ---------- Быстрая сортировка ----------
// pivotType: 1 - с начала, 2 - с конца, 3 - из середины.
// Разбиение Ломуто: после него опорный элемент стоит на своём месте,
// слева от него элементы меньше, справа - не меньше.
int partition(vector<int>& arr, int low, int high, int pivotType) {
    int pivotIndex = low;
    if (pivotType == 2) pivotIndex = high;
    else if (pivotType == 3) pivotIndex = low + (high - low) / 2;

    swap(arr[pivotIndex], arr[high]);                 // опорный в конец
    int pivot = arr[high];

    int i = low - 1;
    for (int j = low; j < high; j++) {
        g_operations++;
        if (arr[j] < pivot) {
            i++;
            swap(arr[i], arr[j]);
        }
    }
    swap(arr[i + 1], arr[high]);
    return i + 1;
}

// Рекурсивно сортируем только меньшую часть, большую - циклом.
// Так глубина рекурсии не больше log2(n) и стек не переполняется
// даже в худшем случае. Время худшего случая O(n^2) при этом не меняется.
void quickSort(vector<int>& arr, int low, int high, int pivotType) {
    while (low < high) {
        int pi = partition(arr, low, high, pivotType);
        if (pi - low < high - pi) {
            quickSort(arr, low, pi - 1, pivotType);
            low = pi + 1;
        } else {
            quickSort(arr, pi + 1, high, pivotType);
            high = pi - 1;
        }
    }
}

// ---------- Вспомогательные функции ----------
bool isSorted(const vector<int>& a) {
    for (int i = 1; i < (int)a.size(); ++i)
        if (a[i - 1] > a[i]) return false;
    return true;
}

// Для больших массивов печатаем только начало
void printArr(const vector<int>& arr) {
    if (arr.empty()) { cout << "Массив пуст\n"; return; }
    const size_t SHOW = 50;
    cout << "[";
    for (size_t i = 0; i < arr.size() && i < SHOW; ++i)
        cout << arr[i] << (i + 1 < arr.size() && i + 1 < SHOW ? ", " : "");
    if (arr.size() > SHOW) cout << ", ... (всего " << arr.size() << ")";
    cout << "]\n";
}

string pivotName(int p) {
    if (p == 1) return "с начала";
    if (p == 2) return "с конца";
    return "из середины";
}

void runTests();

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    vector<int> arr;
    string cmd;
    int pivotType = 3;   // по умолчанию из середины

    while (true) {
        cout << "\n=== Лаба №2: Сортировки ===\n"
             << "1 - ввод (консоль)\n"
             << "2 - ввод (файл)\n"
             << "3 - показать массив\n"
             << "4 - сортировка слиянием (MergeSort)\n"
             << "5 - быстрая сортировка (QuickSort)\n"
             << "6 - опорный элемент QuickSort (сейчас: " << pivotName(pivotType) << ")\n"
             << "7 - автотесты\n"
             << "exit - выход\n> ";
        if (!getline(cin, cmd)) break;
        if (cmd == "exit") break;

        if (cmd == "1") {
            string line;
            int n;
            cout << "N = ";
            getline(cin, line);
            if (!parseInt(line, n) || n < 1 || n > MAX_N) {
                cout << "Ошибка: N - целое число от 1 до " << MAX_N << "\n";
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
            if (!ok || (ss >> tok)) {
                cout << "Ошибка: нужно ввести " << n << " целых чисел через пробел\n";
                continue;                              // старый массив не портится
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
            if (!(f >> tok) || !parseInt(tok, n) || n < 1 || n > MAX_N) {
                cout << "Ошибка файла: первое число N должно быть от 1 до " << MAX_N << "\n";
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
            printArr(arr);
        }
        else if (cmd == "4" || cmd == "5") {
            if (arr.empty()) { cout << "Массив пуст\n"; continue; }
            g_operations = 0;
            auto t0 = chrono::high_resolution_clock::now();
            if (cmd == "4") mergeSort(arr, 0, (int)arr.size() - 1);
            else            quickSort(arr, 0, (int)arr.size() - 1, pivotType);
            auto t1 = chrono::high_resolution_clock::now();
            long long ns = chrono::duration_cast<chrono::nanoseconds>(t1 - t0).count();

            cout << (cmd == "4" ? "MergeSort" : "QuickSort (опорный " + pivotName(pivotType) + ")")
                 << ": " << ns << " нс, сравнений: " << g_operations << "\n";
            cout << "Отсортирован: " << (isSorted(arr) ? "да" : "нет") << "\n";
            printArr(arr);
        }
        else if (cmd == "6") {
            string s;
            cout << "1 - с начала, 2 - с конца, 3 - из середины: ";
            getline(cin, s);
            if (s == "1" || s == "2" || s == "3") {
                pivotType = s[0] - '0';
                cout << "Выбрано: " << pivotName(pivotType) << "\n";
            } else {
                cout << "Неверный ввод, остаётся: " << pivotName(pivotType) << "\n";
            }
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
// Для каждого вида данных считаем сравнения: MergeSort и QuickSort (нач/кон/сер).
void runTests() {
    srand(1);
    int bad = 0;
    const char* kinds[] = {"случайные", "отсортированные", "обратные", "одинаковые"};
    for (int n : {100, 500, 1000}) {
        for (int k = 0; k < 4; ++k) {
            vector<int> base(n);
            for (int i = 0; i < n; ++i)
                base[i] = k == 0 ? rand() % 100000 : k == 1 ? i : k == 2 ? n - i : 7;
            long long cnt[4];                 // merge, quick с начала, с конца, из середины
            bool ok = true;
            for (int a = 0; a < 4; ++a) {
                vector<int> v = base;
                g_operations = 0;
                if (a == 0) mergeSort(v, 0, n - 1);
                else        quickSort(v, 0, n - 1, a);
                cnt[a] = g_operations;
                ok = ok && isSorted(v);
            }
            if (!ok) ++bad;
            cout << (ok ? "PASS " : "FAIL ") << "N=" << n << " " << kinds[k]
                 << ": merge " << cnt[0] << ", quick нач " << cnt[1]
                 << ", кон " << cnt[2] << ", сер " << cnt[3] << "\n";
        }
    }
    cout << (bad == 0 ? "Все тесты пройдены\n" : "Есть ошибки: " + to_string(bad) + "\n");
}

/*
==================== РАСЧЁТ СЛОЖНОСТИ ====================
n - количество элементов. Считаем сравнения элементов.

1) Сортировка слиянием (MergeSort)
   Массив делится пополам, пока не останется 1 элемент: глубина log2(n).
   На каждом уровне все части вместе слиянием обрабатываются за O(n)
   (каждый элемент попадает в слияние один раз).
   T(n) = 2*T(n/2) + O(n)  =>  n * log_2(n)
   Лучший, средний и худший случай: O(n log n) - от входных данных не зависит.
   Память: O(n) (временные массивы при слиянии). Алгоритм устойчивый.

2) Быстрая сортировка (QuickSort)
   Разбиение (partition) делает n-1 сравнений, то есть O(n).
   Лучший случай: опорный делит массив пополам:
       T(n) = 2*T(n/2) + O(n)  =>  O(n log n)
   Худший случай: опорный - минимум или максимум, части n-1 и 0:
       T(n) = T(n-1) + O(n)  =>  (n-1)+(n-2)+...+1 = n(n-1)/2  =>  O(n^2)
   Средний случай (случайные данные): O(n log n), около 1.39*n*log2(n) сравнений.
   Память: O(log n) - рекурсия только в меньшую часть. Алгоритм неустойчивый.

3) Влияние выбора опорного элемента
   - С начала или с конца: на уже отсортированном и обратно отсортированном
     массиве опорный всегда минимум или максимум, разбиение 0 и n-1,
     получаем худший случай O(n^2).
   - Из середины: на отсортированном и обратном массивах середина - это
     медиана, разбиение пополам, O(n log n). На случайных данных все три
     варианта дают примерно одинаковый результат O(n log n).

4) Сравнение
   MergeSort всегда O(n log n), но тратит O(n) памяти.
   QuickSort обычно быстрее на практике (нет копирования), но в худшем
   случае O(n^2) и зависит от выбора опорного элемента.
*/