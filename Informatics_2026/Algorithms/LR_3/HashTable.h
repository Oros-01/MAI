#pragma once
#include <iostream>
#include <string>
#include <cstring>
#include <cstdlib>

// =====================================================================
//  Вспомогательный класс-обёртка для int[]
//  (нужен, чтобы HashTable<T> мог работать с массивом int как с T)
// =====================================================================
struct IntArray {
    int* data;
    int  len;

    IntArray() : data(0), len(0) {}

    IntArray(const int* src, int n) : data(0), len(n) {
        if (n > 0) {
            data = new int[n];
            for (int i = 0; i < n; ++i) data[i] = src[i];
        }
    }

    IntArray(const IntArray& o) : data(0), len(o.len) {
        if (len > 0) {
            data = new int[len];
            for (int i = 0; i < len; ++i) data[i] = o.data[i];
        }
    }

    IntArray& operator=(const IntArray& o) {
        if (this == &o) return *this;
        delete[] data;
        data = 0; len = o.len;
        if (len > 0) {
            data = new int[len];
            for (int i = 0; i < len; ++i) data[i] = o.data[i];
        }
        return *this;
    }

    ~IntArray() { delete[] data; }

    bool operator==(const IntArray& o) const {
        if (len != o.len) return false;
        for (int i = 0; i < len; ++i)
            if (data[i] != o.data[i]) return false;
        return true;
    }
};

inline std::ostream& operator<<(std::ostream& os, const IntArray& a) {
    os << "[";
    for (int i = 0; i < a.len; ++i) {
        if (i) os << ",";
        os << a.data[i];
    }
    os << "]";
    return os;
}

// =====================================================================
//  Метод разрешения коллизий
// =====================================================================
enum CollisionMethod {
    CHAINING = 0,
    OPEN_ADDRESSING = 1
};

// =====================================================================
//  Шаблонный класс HashTable<T>
//  Внутри него:
//    - 3 хэш-функции для каждого типа (выбор по индексу 0/1/2)
//    - оба метода разрешения коллизий
//    - все основные операции
//    - метрики (collisions, probes) для анализа
// =====================================================================
template<typename T>
class HashTable {
public:
    // ------------------ Публичный API ------------------
    HashTable(const std::string& name,
              int capacity,
              int hashFuncIndex,
              CollisionMethod method);

    ~HashTable();

    void add(const T& data);
    bool isContains(const T& data) const;
    int  getHash(const T& data) const;
    T    getData(int hash) const;
    bool deleteData(const T& data);
    int  size() const;
    bool isEmpty() const;
    void clear();
    void print() const;

    // метрики для анализа
    int       getCollisions() const { return collisions_; }
    long long getProbes()     const { return probes_; }
    const std::string& getName() const { return name_; }
    int       getCapacity()   const { return capacity_; }

    // сброс метрик перед экспериментом
    void resetMetrics() { collisions_ = 0; probes_ = 0; }

private:
    // ------------------ Внутренние структуры ------------------
    struct Slot { //в class по умолчанию private, в struct по умолчанию public
        T    data;
        int  state;   // 0 = EMPTY, 1 = USED, 2 = DELETED
        Slot() : data(), state(0) {} //конструктор
    };

    struct ChainNode {
        T          data;
        ChainNode* next;
        ChainNode(const T& d) : data(d), next(0) {}
    };

    // ------------------ Поля ------------------
    std::string     name_;
    int             capacity_;
    int             size_;
    int             hashFuncIndex_;
    CollisionMethod method_;

    Slot*        slots_;    // для открытой адресации, это адрес первой ячейки всего массива
    ChainNode**  chains_;   // для цепочек

    mutable int       collisions_;
    mutable long long probes_;

    // ------------------ Запрет копирования ------------------
    HashTable(const HashTable&);
    HashTable& operator=(const HashTable&);

    // ------------------ Вспомогательное ------------------
    void allocate();
    void freeStorage();
    void rehashIfNeeded();
    void rehash(int newCapacity);

    // ----- Хэш-функции -----
    // Компилятор выберет нужную специализацию по типу T.
    static int hashByIndex(const T& data, int tableSize, int idx);
};

// =====================================================================
//  СПЕЦИАЛИЗАЦИИ: наборы из 3 хэш-функций под каждый тип
// =====================================================================

// ---------------- int ----------------
template<>
int HashTable<int>::hashByIndex(const int& x, int tableSize, int idx) {
    switch (idx) { //если idx != 1,2, то default, если idx == 1, то case 1, если idx == 2, то case 2
        case 1: { // мультипликативный (Knuth)
            unsigned int ux = (unsigned int)x;
            unsigned int A  = 2654435761u;
            unsigned int h  = ux * A;
            return (int)(h % (unsigned)tableSize);
        }
        case 2: { // сумма цифр числа
            unsigned int u = (unsigned int)x;  // число без знака
            unsigned int sum = 0;
            while (u > 0) {
                sum += u % 10;   // взять последнюю цифру, например u = 253, u % 10 = 3
                u /= 10;         // отбросить её последнюю цифру, u /= 10 =25
            }
            return (int)(sum % (unsigned)tableSize);
        }
        default: { // просто x % size
            int h = x % tableSize;
            if (h < 0) h += tableSize;
            return h;
        }
    }
}

// ---------------- std::string ----------------
template<>
int HashTable<std::string>::hashByIndex(const std::string& s, int tableSize, int idx) {
    unsigned long long h = 0;
    switch (idx) {
        case 1: { // полиномиальный
            const unsigned long long P = 31;
            for (size_t i = 0; i < s.size(); ++i)
                h = h * P + (unsigned char)s[i];
            return (int)(h % (unsigned long long)tableSize);
        }
        case 2: { // DJB2
            h = 5381;
            for (size_t i = 0; i < s.size(); ++i)
                h = ((h << 5) + h) + (unsigned char)s[i];
            return (int)(h % (unsigned long long)tableSize);
        }
        default: { // простая сумма кодов
            int sum = 0;
            for (size_t i = 0; i < s.size(); ++i)
                sum += (unsigned char)s[i];
            return sum % tableSize;
        }
    }
}

// ---------------- IntArray ----------------
template<>
int HashTable<IntArray>::hashByIndex(const IntArray& a, int tableSize, int idx) {
    switch (idx) {
        case 1: { // полиномиальный
            unsigned long long h = 0;
            const unsigned long long P = 31;
            for (int i = 0; i < a.len; ++i)
                h = h * P + (unsigned int)a.data[i];
            return (int)(h % (unsigned long long)tableSize);
        }
        case 2: { // сумма с учётом позиции
            unsigned int h = 0;
            for (int i = 0; i < a.len; ++i)
                h += (unsigned int)a.data[i] * (i + 1);
            return (int)(h % (unsigned)tableSize);
        }
        default: { // простая сумма
            int sum = 0;
            for (int i = 0; i < a.len; ++i) sum += a.data[i];
            int h = sum % tableSize;
            if (h < 0) h += tableSize;
            return h;
        }
    }
}

// =====================================================================
//  Реализация методов HashTable<T>
// =====================================================================

template<typename T>
HashTable<T>::HashTable(const std::string& name, int capacity,
                        int hashFuncIndex, CollisionMethod method)
    : name_(name), capacity_(capacity < 8 ? 8 : capacity),
      size_(0), hashFuncIndex_(hashFuncIndex),
      method_(method), slots_(0), chains_(0),
      collisions_(0), probes_(0) {
    allocate();
}

template<typename T>
HashTable<T>::~HashTable() {
    clear();
    freeStorage();
}

template<typename T>
void HashTable<T>::allocate() { //супер new, выделяет память под хранение, но ещё и выбирает создать
    if (method_ == CHAINING) { //массив указателей(ChainNode*[]) или массив объектов Slot[]
        chains_ = new ChainNode*[capacity_]; //массив указателей
        for (int i = 0; i < capacity_; ++i) chains_[i] = 0;
    } else {
        slots_ = new Slot[capacity_]; //массив объектов
    }
}

template<typename T>
void HashTable<T>::freeStorage() {
    delete[] slots_;  slots_  = 0;
    delete[] chains_; chains_ = 0;
}

// ---------- add ----------
template<typename T>
void HashTable<T>::add(const T& data) {
    rehashIfNeeded();

    if (method_ == CHAINING) {
        int h = hashByIndex(data, capacity_, hashFuncIndex_);

        // проверка на дубликат
        ChainNode* cur = chains_[h];
        while (cur) {
            if (cur->data == data) return;
            cur = cur->next;
        }
        if (chains_[h] != 0) collisions_++;   // коллизия (в ведре уже есть)

        ChainNode* nn = new ChainNode(data);
        nn->next = chains_[h];
        chains_[h] = nn;
        size_++;
    } else {
        int h = hashByIndex(data, capacity_, hashFuncIndex_);
        int firstHash = h;
        bool firstStep = true;
        while (slots_[h].state == 1) {            // USED
            if (slots_[h].data == data) return;   // дубликат
            if (firstStep) { collisions_++; firstStep = false; }
            h = (h + 1) % capacity_;
            if (h == firstHash) return;           // таблица полна
        }
        slots_[h].data  = data;
        slots_[h].state = 1;                      // USED
        size_++;
    }
}

// ---------- isContains ----------
template<typename T>
bool HashTable<T>::isContains(const T& data) const {
    probes_ = 0;

    if (method_ == CHAINING) {
        int h = hashByIndex(data, capacity_, hashFuncIndex_);
        ChainNode* cur = chains_[h];
        while (cur) {
            probes_++;
            if (cur->data == data) return true;
            cur = cur->next;
        }
        return false;
    } else {
        int h = hashByIndex(data, capacity_, hashFuncIndex_);
        int firstHash = h;
        while (slots_[h].state != 0) {            // пока не EMPTY
            probes_++;
            if (slots_[h].state == 1 && slots_[h].data == data)
                return true;
            h = (h + 1) % capacity_;
            if (h == firstHash) break;
        }
        return false;
    }
}

// ---------- getHash ----------
template<typename T>
int HashTable<T>::getHash(const T& data) const {
    return hashByIndex(data, capacity_, hashFuncIndex_);
}

// ---------- getData ----------
template<typename T>
T HashTable<T>::getData(int hash) const {
    if (hash < 0 || hash >= capacity_) return T();

    if (method_ == CHAINING) {
        if (chains_[hash]) return chains_[hash]->data;
        return T();
    } else {
        return (slots_[hash].state == 1) ? slots_[hash].data : T();
    }
}

// ---------- deleteData ----------
template<typename T>
bool HashTable<T>::deleteData(const T& data) {
    if (method_ == CHAINING) {
        int h = hashByIndex(data, capacity_, hashFuncIndex_);
        ChainNode* cur  = chains_[h];
        ChainNode* prev = 0;
        while (cur) {
            if (cur->data == data) {
                if (prev) prev->next = cur->next;
                else      chains_[h]  = cur->next;
                delete cur;
                size_--;
                return true;
            }
            prev = cur;
            cur  = cur->next;
        }
        return false;
    } else {
        int h = hashByIndex(data, capacity_, hashFuncIndex_);
        int firstHash = h;
        while (slots_[h].state != 0) {
            if (slots_[h].state == 1 && slots_[h].data == data) {
                slots_[h].state = 2;    // DELETED (tombstone)
                size_--;
                return true;
            }
            h = (h + 1) % capacity_;
            if (h == firstHash) break;
        }
        return false;
    }
}

// ---------- size / isEmpty / clear ----------
template<typename T>
int HashTable<T>::size() const { return size_; }

template<typename T>
bool HashTable<T>::isEmpty() const { return size_ == 0; }

template<typename T>
void HashTable<T>::clear() {
    if (method_ == CHAINING && chains_) {
        for (int i = 0; i < capacity_; ++i) {
            ChainNode* cur = chains_[i];
            while (cur) {
                ChainNode* nx = cur->next;
                delete cur;
                cur = nx;
            }
            chains_[i] = 0;
        }
    } else if (slots_) {
        for (int i = 0; i < capacity_; ++i)
            slots_[i].state = 0;
    }
    size_ = 0;
    collisions_ = 0;
    probes_ = 0;
}

// ---------- print ----------
template<typename T>
void HashTable<T>::print() const {
    std::cout << "=== Table '" << name_ << "' ("
              << (method_ == CHAINING ? "chaining" : "open addressing")
              << "), hashFn=" << hashFuncIndex_
              << ", size=" << size_ << "/" << capacity_ << " ===\n";

    if (method_ == CHAINING) {
        for (int i = 0; i < capacity_; ++i) {
            ChainNode* cur = chains_[i];
            while (cur) {
                std::cout << "[" << i << "] - " << cur->data << "\n";
                cur = cur->next;
            }
        }
    } else {
        for (int i = 0; i < capacity_; ++i) {
            if (slots_[i].state == 1)
                std::cout << "[" << i << "] - " << slots_[i].data << "\n";
        }
    }
}

// ---------- rehash ----------
template<typename T>
void HashTable<T>::rehashIfNeeded() { //сначала удаляем старый, потом создаём новый
    if ((double)(size_ + 1) / capacity_ > 0.75) //нужно для избежания утечки памяти
        rehash(capacity_ * 2);
}

template<typename T>
void HashTable<T>::rehash(int newCapacity) {
    // 1) собираем все данные во временный массив
    T* tmp = new T[size_];
    int idx = 0;

    if (method_ == CHAINING) {
        for (int i = 0; i < capacity_; ++i) {
            ChainNode* cur = chains_[i];
            while (cur) { tmp[idx++] = cur->data; cur = cur->next; }
        }
    } else {
        for (int i = 0; i < capacity_; ++i)
            if (slots_[i].state == 1) tmp[idx++] = slots_[i].data;
    }

    // 2) освобождаем старые структуры
    clear();
    freeStorage();

    // 3) новая ёмкость
    capacity_ = newCapacity;
    allocate();

    // 4) перевставляем
    for (int i = 0; i < idx; ++i) add(tmp[i]);
    delete[] tmp;
}