#include <algorithm>   // std::max (verifyPlanByBruteForce: bestValue = max(...)),
                       // std::find (runTaskForm, runInteractiveMenu: поиск id в dependencies)
#include <chrono>      // std::chrono::steady_clock, duration_cast — замер времени
                       // в buildPlan и verifyPlanByBruteForce
#include <cstdlib>     // std::system — main: system("chcp 65001 > nul") для UTF-8 в Windows
#include <ctime>       // time_t, time(), mktime(), difftime(), struct tm — парсинг дедлайна
                       // (parseDeadline), «сейчас» в computeEffectiveScore, getAvailableTasks, buildPlan
#include <fstream>     // std::ifstream, std::ofstream — loadFromFile / saveToFile
                       // + проверка ifstream(target).is_open() в меню
#include <iomanip>     // std::get_time (parseDeadline: разбор "YYYY-MM-DD"),
                       // std::quoted (printTask / parseTaskFrom: строки с пробелами в файле)
#include <iostream>    // std::cin, std::cout, std::istream, std::ostream — весь ввод/вывод
#include <map>         // std::map — idToPosition (id → позиция в taskList),
                       // plans (таблица ДП), bitById (в preparePlanCandidates)
#include <sstream>     // std::istringstream, std::ostringstream — разбор аргументов команд
                       // (runCliCommand, runInteractiveMenu), buildSnapshot
#include <stdexcept>   // std::runtime_error — все throw в коде
#include <string>      // std::string, std::to_string — везде
#include <utility>     // std::pair (Key в findOptimalPlan, PlanResult-обёртки),
                       // std::move (applyChanges, findOptimalPlan, nextPlans),
                       // std::swap (PriorityHeap::siftUp/siftDown)
#include <vector>      // std::vector — taskList, snapshots в UndoHistory, dependencies,
                       // candidates, taskIds в PlanResult

using namespace std;





// Модель задачи
struct Task {
    int id = 0;
    int priority = 0;
    int minutes = 0;
    string title;
    string description;
    string category;
    string deadline;   // формат YYYY-MM-DD
    string status;     // new | doing | done
    vector<int> dependencies;
};



namespace ui {
void showTasks(const vector<Task>& tasks); //объявление функции показа задач.
}



// Собственный стек для отмены: хранит снимки всего списка задач.
// Каждое изменение списка кладёт сюда предыдущее состояние целиком.

class UndoHistory { //Last In Firt Out //последним положил, первым взял.
    vector<vector<Task>> snapshots;
//снимок — это полная копия всего списка задач на некоторый момент времени.
//то есть на каждое новое изменение у нас новый список
//это нужно для того, чтобы когда пользователь решил отменить задачу
//мы из стека брали верхнюю копию и делали ещё текущей таблицей.
public:
    void push(const vector<Task>& state) {
        snapshots.push_back(state);
    }

    vector<Task> pop() { //будем вызывать при undoLastChanghe
        if (snapshots.empty())
            throw runtime_error("История пуста");
        vector<Task> state = std::move(snapshots.back());
        snapshots.pop_back();//удаляем последний элемент
        return state;
    }
};






// Поиск подстроки алгоритмом Кнута — Морриса — Пратта.
// Регистр учитывается, как и требует формулировка «присутствует подстрока».


//Ищем фразу(подстроку) в строке(title и в description)
class SubstringMatcher {//будем вызывать в TaskManager::filterTasks
public:
    bool contains(const string& text, const string& pattern) const {
        if (pattern.empty())
            return true;

        // prefixLength[i] — длина наибольшего собственного префикса pattern[0..i],
        // совпадающего с суффиксом той же части. Нужна для отката при несовпадении.
        vector<size_t> prefixLength(pattern.size());
        for (size_t i = 1, matched = 0; i < pattern.size(); ++i) {
            while (matched > 0 && pattern[i] != pattern[matched])
                matched = prefixLength[matched - 1];
            if (pattern[i] == pattern[matched])
                ++matched;
            prefixLength[i] = matched;
        }

        // Идём по тексту один раз. При несовпадении индекс текста не откатываем —
        // только сдвигаем длину совпавшего префикса по таблице.
        for (size_t i = 0, matched = 0; i < text.size(); ++i) {
            while (matched > 0 && text[i] != pattern[matched])
                matched = prefixLength[matched - 1];
            if (text[i] == pattern[matched])
                ++matched;
            if (matched == pattern.size())
                return true;
        }
        return false;
    }
};




// Разбор срока: YYYY-MM-DD → время окончания этого дня (23:59:59 по локали).
// mktime умеет «31 апреля превратить в 1 мая», поэтому сверяем поля до/после.

time_t parseDeadline(const string& text) { //парсим дедлайн задачи.
    tm parsed{};
    istringstream input(text);
    input >> get_time(&parsed, "%Y-%m-%d"); //разбираем строку 
    if (text.size() != 10 || !input || input.peek() != EOF)
        throw runtime_error("Дата: YYYY-MM-DD");

    parsed.tm_hour = 23;
    parsed.tm_min  = 59;
    parsed.tm_sec  = 59;
    parsed.tm_isdst = -1;

    const int originalDay   = parsed.tm_mday;
    const int originalMonth = parsed.tm_mon;
    const int originalYear  = parsed.tm_year;
   
    const time_t timestamp = mktime(&parsed); //превращаем дату и время в число секунд с типом данных time_t
    const bool dateChanged = originalDay   != parsed.tm_mday
                          || originalMonth != parsed.tm_mon
                          || originalYear  != parsed.tm_year;
    if (timestamp == time_t(-1) || dateChanged)
        throw runtime_error("Некорректная дата");
    return timestamp;
}





//Итоговая оценка P * 10: P = 0.5*P1 + 0.3*P2.
//Храним в десятых долях — целое сравнение без ошибок округления.
//P1 — пользовательский приоритет 0..10,(выбирает пользователь)
//P2 — срочность 0..10 (10 — дедлайн уже почти наступил).
//
int computeEffectiveScore(const Task& task, time_t now) {
    constexpr double minutesPerDay = 24.0 * 60.0;
    constexpr double horizonDays = 30.0;
    constexpr double horizonMinutes = horizonDays * minutesPerDay;

    const double minutesLeft =
        difftime(parseDeadline(task.deadline), now) / 60.0;//время до дедлайна в минутах

    const double spareMinutes = minutesLeft - task.minutes;//время до дедлайна с вычетом времени задачи

    double urgency = 10.0;

    if (spareMinutes > 0.0) {
        urgency = 10.0 / (1.0 + spareMinutes / horizonMinutes);
    }

    const int urgencyInt = static_cast<int>(urgency + 0.5);

    return 5 * task.priority + 3 * urgencyInt;
}
/*
int computeEffectiveScore(const Task& task, time_t now) {
    constexpr double minutesPerDay = 24.0 * 60.0;
    constexpr double horizonDays   = 365.0; // на каком сроке срочность плавно доходит до 0

    const double minutesLeft  = difftime(parseDeadline(task.deadline), now) / 60.0;
    const double spareMinutes = minutesLeft - task.minutes;

    double urgency = 0.0;
    if (spareMinutes <= 0.0) {
        urgency = 10.0; // дедлайн вышел
    } else {
        const double daysLeft = spareMinutes / minutesPerDay;
        
        urgency = 10.0 * (1.0 - daysLeft / horizonDays);
        if (urgency < 0.0) urgency = 0.0;
    }

    // P = 0.5*P1 + 0.3*P2, храним P*10 целым: 5*P1 + 3*P2.
    const int urgencyInt = static_cast<int>(urgency + 0.5);
    return 5 * task.priority + 3 * urgencyInt;
}
*/


// Элемент приоритетной очереди: id задачи + её целочисленная оценка.
struct HeapEntry { //куча хранит 2 значения, Task тяжелее, поэтому храним только id
    int id; //индентификатор задачи
    int value; //итоговый приоритет задачи считающийся по формуле
};




// Собственная бинарная max-куча. В корне — задача с максимальной оценкой.
// При равных оценках берём задачу с меньшим id, чтобы порядок был детерминированным.
class PriorityHeap {
    vector<HeapEntry> items;


    //выбираем по id, если value одинаковое
    bool hasHigherPriority(const HeapEntry& first, const HeapEntry& second) const {
        return first.value > second.value
            || (first.value == second.value && first.id < second.id);
    }

    void siftUp(size_t index) { //вызывается при добавлении элемента в кучу(тк элемент добавляется в конец вектора)
        while (index > 0) {
            const size_t parent = (index - 1) / 2;
            if (!hasHigherPriority(items[index], items[parent]))
                break;
            swap(items[index], items[parent]);
            index = parent;
        }
    }

    void siftDown(size_t index) {//выбираем новый корень(самый большой приоритет) для кучи,
                                  //после удаления прошлого корня
        while (true) {
            size_t best      = index;
            const size_t left  = 2 * index + 1;
            const size_t right = left + 1;

            if (left < items.size() && hasHigherPriority(items[left], items[best]))
                best = left;
            if (right < items.size() && hasHigherPriority(items[right], items[best]))
                best = right;
            if (best == index)
                break;
            swap(items[index], items[best]);
            index = best;
        }
    }

public:
    bool isEmpty() const {
        return items.empty();
    }

    void push(const HeapEntry& entry) { //добавляем новый элемент в кучу
        items.push_back(entry);
        siftUp(items.size() - 1);
    }

    HeapEntry peek() const { //посмотреть максимум без удаления
        if (items.empty())
            throw runtime_error("Куча пуста");
        return items.front();
    }

    void removeById(int id) { //удалить по ID
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i].id != id)
                continue;

            // Заменяем удалённый последним. Если удалили хвост — всё готово.
            items[i] = items.back();
            items.pop_back();
            if (i == items.size())
                return;

            // Просеиваем в ту сторону, куда «нарушен порядок».
            if (i > 0 && hasHigherPriority(items[i], items[(i - 1) / 2]))
                siftUp(i);
            else
                siftDown(i);
            return;
        }
    }

    void updateValue(int id, int newValue) { //изменить приоритет для задачи с тек. ID
        removeById(id);
        push({id, newValue});
    }

    HeapEntry pop() { 
        const HeapEntry top = peek();
        removeById(top.id);
        return top;
    }
};



// Сортировка слиянием из ЛР2. Стабильная: при равных ключах левый элемент идёт первым.
bool shouldComeFirst(const Task& first, const Task& second, const string& key) {//вызывается TaskManager::getStorted
    if (key == "priority")
        return first.priority > second.priority;
    if (key == "deadline")
        return first.deadline < second.deadline;
    return first.minutes < second.minutes;
}

void mergeSort(vector<Task>& tasks, int left, int right, const string& key) {
    if (left >= right)
        return;

    const int middle = left + (right - left) / 2;
    mergeSort(tasks, left, middle, key);
    mergeSort(tasks, middle + 1, right, key);

    vector<Task> merged;
    int firstIndex  = left;
    int secondIndex = middle + 1;
    while (firstIndex <= middle && secondIndex <= right) {
        if (shouldComeFirst(tasks[secondIndex], tasks[firstIndex], key))
            merged.push_back(tasks[secondIndex++]);
        else
            merged.push_back(tasks[firstIndex++]);
    }
    while (firstIndex <= middle)
        merged.push_back(tasks[firstIndex++]);
    while (secondIndex <= right)
        merged.push_back(tasks[secondIndex++]);

    for (size_t i = 0; i < merged.size(); ++i)
        tasks[left + i] = std::move(merged[i]);
}



// Общий формат чтения/записи задачи. quoted() позволяет строкам содержать пробелы.
Task parseTaskFrom(istream& input) {
    Task task;
    int dependencyCount = 0;
    const bool headerOk =
        static_cast<bool>(input >> task.id
                               >> quoted(task.title)
                               >> quoted(task.description)
                               >> quoted(task.category)
                               >> task.priority
                               >> task.minutes
                               >> task.deadline
                               >> task.status
                               >> dependencyCount);
    if (!headerOk || dependencyCount < 0 || dependencyCount > 10000)
        throw runtime_error("Неверный формат задачи");

    for (int i = 0; i < dependencyCount; ++i) {
        int dependencyId = 0;
        if (!(input >> dependencyId))
            throw runtime_error("Нет ID зависимости");
        task.dependencies.push_back(dependencyId);
    }
    return task;
}

void printTask(const Task& task, ostream& output = cout) {
    output << task.id << ' '
           << quoted(task.title) << ' '
           << quoted(task.description) << ' '
           << quoted(task.category) << ' '
           << task.priority << ' '
           << task.minutes << ' '
           << task.deadline << ' '
           << task.status << ' '
           << task.dependencies.size();
    for (int id : task.dependencies)
        output << ' ' << id;
    output << '\n';
}



// Ядро: хранит задачи, индекс id→позиция, историю изменений.
// Все мутации идут через applyChanges(): сначала проверяем копию,
// при ошибке исходное состояние и история не трогаются.
class TaskManager {
    vector<Task> taskList;
    map<int, size_t> idToPosition;   // id задачи -> её позиция в taskList(поиск задачи по id)
    UndoHistory undoHistory;

    static map<int, size_t> buildIndexMap(const vector<Task>& tasks) {
        map<int, size_t> positions;
        for (size_t i = 0; i < tasks.size(); ++i) {
            const Task& task = tasks[i];
            const bool idOk = task.id > 0;
            const bool idUnique = positions.emplace(task.id, i).second;
            const bool titleOk  = !task.title.empty();
            const bool priorityOk = task.priority >= 0 && task.priority <= 10;
            const bool minutesOk  = task.minutes > 0;
            const bool statusOk   = task.status == "new"
                                 || task.status == "doing"
                                 || task.status == "done";
            if (!idOk || !idUnique || !titleOk || !priorityOk || !minutesOk || !statusOk)
                throw runtime_error("Некорректная задача или повтор ID");
            parseDeadline(task.deadline);
        }
        return positions;
    }

    enum class Visit { Unvisited, Visiting, Finished };

    static void dfsVisit(size_t index,
                         const vector<Task>& tasks,
                         const map<int, size_t>& positions,
                         vector<Visit>& state,
                         vector<size_t>& order) {
        if (state[index] == Visit::Visiting)
            throw runtime_error("Циклическая зависимость");
        if (state[index] == Visit::Finished)
            return;

        state[index] = Visit::Visiting;
        for (int dependencyId : tasks[index].dependencies) {
            const auto dependencyIt = positions.find(dependencyId);
            if (dependencyIt == positions.end())
                throw runtime_error("Нет зависимости ID " + to_string(dependencyId));
            const size_t dependencyIndex = dependencyIt->second;
            if (tasks[index].status != "new" && tasks[dependencyIndex].status != "done")
                throw runtime_error("Начатая/завершённая задача требует завершённых зависимостей");
            dfsVisit(dependencyIndex, tasks, positions, state, order);
        }
        state[index] = Visit::Finished;
        order.push_back(index);
    }

    static vector<size_t> topologicalSort(const vector<Task>& tasks,
                                          const map<int, size_t>& positions) {
        vector<Visit> state(tasks.size(), Visit::Unvisited);
        vector<size_t> order; //вектор индексов taskList, в котором зависимости идут раньше зависимых
        for (size_t i = 0; i < tasks.size(); ++i)
            dfsVisit(i, tasks, positions, state, order);
        return order;
    }

    void applyChanges(vector<Task> updatedTasks) {
        auto updatedIndex = buildIndexMap(updatedTasks);
        topologicalSort(updatedTasks, updatedIndex);
        undoHistory.push(taskList);
        taskList  = std::move(updatedTasks);
        idToPosition = std::move(updatedIndex);
    }

public:
    const Task& findById(int id) const { //бинарный поиск через map
        const auto it = idToPosition.find(id);
        if (it == idToPosition.end())
            throw runtime_error("ID не найден");
        return taskList[it->second];
    }

    void addTask(const Task& task) {
        vector<Task> updated = taskList;
        updated.push_back(task);
        applyChanges(std::move(updated));
    }

    void replaceTask(const Task& task) {
        findById(task.id);
        vector<Task> updated = taskList;
        updated[idToPosition.at(task.id)] = task;
        applyChanges(std::move(updated));
    }

    void removeTask(int id) {
        findById(id);
        vector<Task> updated = taskList;
        updated.erase(updated.begin() + idToPosition.at(id));
        applyChanges(std::move(updated));
    }

    void undoLastChange() {
        taskList = undoHistory.pop();
        idToPosition = buildIndexMap(taskList);
    }

    int generateNextId() const {
        int candidateId = 1;
        while (idToPosition.count(candidateId))
            ++candidateId;
        return candidateId;
    }

    const vector<Task>& getAllTasks() const {
        return taskList;
    }

    // Отдельный вызов в начале сессии: первичная загрузка не должна отменяться.
    void resetHistory() {
        undoHistory = UndoHistory{};
    }

    void loadFromFile(const string& path) {
        ifstream file(path);
        int taskCount = 0;
        if (!(file >> taskCount) || taskCount < 0 || taskCount > 10000)
            throw runtime_error("Не удалось прочитать файл");

        vector<Task> updated;
        for (int i = 0; i < taskCount; ++i)
            updated.push_back(parseTaskFrom(file));

        string extra;
        if (file >> extra)
            throw runtime_error("Лишние данные");
        applyChanges(std::move(updated));
    }

    void saveToFile(const string& path) const {
        ofstream file(path);
        if (!file)
            throw runtime_error("Не удалось открыть файл");
        file << taskList.size() << '\n';
        for (const Task& task : taskList)
            printTask(task, file);
        file.close();
        if (!file)
            throw runtime_error("Ошибка записи");
    }

    vector<Task> filterTasks(const string& field = "", const string& value = "") const {
        vector<Task> result;
        SubstringMatcher matcher;
        for (const Task& task : taskList) {
            const bool noFilter   = field.empty();
            const bool byCategory = field == "category" && task.category == value;
            const bool byStatus   = field == "status"   && task.status   == value;
            const bool byText     = field == "search"
                                  && (matcher.contains(task.title, value)
                                      || matcher.contains(task.description, value));
            if (noFilter || byCategory || byStatus || byText)
                result.push_back(task);
        }
        return result;
    }

    vector<Task> getSortedTasks(const string& key) const {
        if (key != "priority" && key != "deadline" && key != "minutes")
            throw runtime_error("priority/deadline/minutes");
        vector<Task> sortedCopy = taskList;
        mergeSort(sortedCopy, 0, static_cast<int>(sortedCopy.size()) - 1, key);
        return sortedCopy;
    }

    // Кучу строим заново: срочность зависит от текущего времени.
    // В выборку попадают только не выполненные задачи с закрытыми зависимостями.
    vector<HeapEntry> getAvailableTasks(bool includeAll) const {//внутреннее хранилище бинарной кучи
        PriorityHeap heap;
        const time_t now = time(nullptr);

        for (const Task& task : taskList) {
            bool ready = task.status != "done";
            for (int dependencyId : task.dependencies)
                if (findById(dependencyId).status != "done")
                    ready = false;
            if (ready)
                heap.push({task.id, computeEffectiveScore(task, now)});
        }

        vector<HeapEntry> result;
        while (!heap.isEmpty()) {
            result.push_back(heap.pop());
            if (!includeAll)
                break;
        }
        return result;
    }

private:
    using BitMask = unsigned long long;

    struct PlanCandidate {
        int id;
        int minutes;
        int value;
        BitMask required;   // биты ещё не выполненных предшественников
        BitMask ownBit;     // бит этой задачи, если от неё зависят другие
    };

    // Для цепочки 1 → 2 → 3 хватит двух битов: у задачи 3 нет последователей.
    vector<PlanCandidate> preparePlanCandidates(time_t now) const {
        const auto order = topologicalSort(taskList, idToPosition);

        map<int, BitMask> bitById;
        for (size_t position : order) {
            const Task& task = taskList[position];
            if (task.status == "done")
                continue;
            for (int dependencyId : task.dependencies) {
                if (findById(dependencyId).status == "done" || bitById.count(dependencyId))
                    continue;
                if (bitById.size() == 63)
                    throw runtime_error("Слишком много задач-предшественников (максимум 63)");
                const BitMask bit = BitMask{1} << bitById.size();
                bitById.emplace(dependencyId, bit);
            }
        }

        vector<PlanCandidate> candidates;
        for (size_t position : order) {
            const Task& task = taskList[position];
            if (task.status == "done")
                continue;
            BitMask required = 0;
            for (int dependencyId : task.dependencies)
                if (bitById.count(dependencyId))
                    required |= bitById.at(dependencyId);
            const BitMask ownBit = bitById.count(task.id) ? bitById.at(task.id) : 0;
            candidates.push_back({task.id, task.minutes, computeEffectiveScore(task, now),
                                  required, ownBit});
        }
        return candidates;
    }

    struct PlanResult { 
        int value = 0;
        vector<int> taskIds;
    };

    // Рюкзак с зависимостями: состояние = (потраченные минуты, маска выбранных
    // предшественников). Храним только достижимые состояния (разреженная таблица).
    static pair<int, PlanResult> findOptimalPlan(const vector<PlanCandidate>& candidates,
                                                 int budgetMinutes,
                                                 long long& statesChecked) {

        using Key = pair<int, BitMask>; //битовая маска показывает какие предшественники уже вошли в план
                                        //int сколько минут уже занято выбранными задачами
        map<Key, PlanResult> plans; // сама таблица Динамического программирования
        plans[{0, 0}] = PlanResult{}; //стартовая ячейка таблицы

        for (const PlanCandidate& candidate : candidates) {
            // Копия уже содержит варианты «без этой задачи». Добавляем её только к
            // старым вариантам, чтобы задача не попала в план дважды.
            auto nextPlans = plans;
            for (const auto& [key, plan] : plans) {
                ++statesChecked;
                const auto [usedMinutes, selected] = key;
                if (candidate.minutes > budgetMinutes - usedMinutes)
                    continue;
                // Все обязательные предшественники уже должны быть в плане.
                if ((selected & candidate.required) != candidate.required)
                    continue;

                const Key newKey = {usedMinutes + candidate.minutes,
                                    selected | candidate.ownBit};
                const int newValue = plan.value + candidate.value;
                const auto existing = nextPlans.find(newKey);
                if (existing != nextPlans.end() && existing->second.value >= newValue)
                    continue;

                PlanResult extended = plan;
                extended.value = newValue;
                extended.taskIds.push_back(candidate.id);
                nextPlans[newKey] = std::move(extended);
            }
            if (nextPlans.size() > 300000)
                throw runtime_error("Превышен лимит состояний ДП (300000)");
            plans = std::move(nextPlans);
        }

        // При равной ценности оставляем первый план: ключи map идут по минутам,
        // значит выбранный вариант тратит меньше времени.
        auto best = plans.begin();
        for (auto it = plans.begin(); it != plans.end(); ++it)
            if (it->second.value > best->second.value)
                best = it;
        return {best->first.first, std::move(best->second)};
    }

    // Для небольших наборов перебираем все подмножества и сверяемся с ДП.
    void verifyPlanByBruteForce(const vector<PlanCandidate>& candidates,
                                int budgetMinutes,
                                int expectedValue) const {
        const auto start = chrono::steady_clock::now();

        map<int, BitMask> subsetBit;
        for (size_t i = 0; i < candidates.size(); ++i)
            subsetBit[candidates[i].id] = BitMask{1} << i;

        const BitMask subsetCount = BitMask{1} << candidates.size();
        int bestValue = 0;
        for (BitMask subset = 0; subset < subsetCount; ++subset) {
            int usedMinutes = 0;
            int totalValue  = 0;
            bool valid = true;

            for (size_t i = 0; i < candidates.size(); ++i) {
                if ((subset & (BitMask{1} << i)) == 0)
                    continue;
                const PlanCandidate& candidate = candidates[i];
                if (candidate.minutes > budgetMinutes - usedMinutes) {
                    valid = false;
                    break;
                }
                for (int dependencyId : findById(candidate.id).dependencies) {
                    const auto dependency = subsetBit.find(dependencyId);
                    if (dependency != subsetBit.end()
                        && (subset & dependency->second) == 0) {
                        valid = false;
                        break;
                    }
                }
                if (!valid)
                    break;
                usedMinutes += candidate.minutes;
                totalValue  += candidate.value;
            }
            if (valid)
                bestValue = max(bestValue, totalValue);
        }

        const auto elapsed = chrono::steady_clock::now() - start;
        cout << "Перебор: " << bestValue / 10.0
             << "; вариантов: " << subsetCount
             << "; время: " << chrono::duration_cast<chrono::microseconds>(elapsed).count()
             << " мкс; " << (bestValue == expectedValue ? "совпадает" : "ОШИБКА") << '\n';
    }

public:
    void buildPlan(int budgetMinutes, bool forMenu = false) const {
        if (budgetMinutes < 0 || budgetMinutes > 100000)
            throw runtime_error("Время: 0..100000 минут");

        const auto start = chrono::steady_clock::now();
        const auto candidates = preparePlanCandidates(time(nullptr));
        long long statesChecked = 0;
        const auto [usedMinutes, bestPlan] =
            findOptimalPlan(candidates, budgetMinutes, statesChecked);
        const auto elapsed = chrono::steady_clock::now() - start;

        if (forMenu) {
            if (bestPlan.taskIds.empty()) {
                cout << "  Нет задач для этого плана. Проверьте запас времени и список задач.\n";
                return;
            }
            vector<Task> ordered;
            for (int id : bestPlan.taskIds)
                ordered.push_back(findById(id));
            cout << "  Порядок выполнения   /   " << usedMinutes
                 << " из " << budgetMinutes << " мин"
                 << "   /   Оценка " << bestPlan.value / 10.0 << "\n\n";
            ui::showTasks(ordered);
            return;
        }

        cout << "План (в порядке зависимостей):\n";
        for (int id : bestPlan.taskIds)
            printTask(findById(id));
        cout << "Минут: " << usedMinutes
             << "; ценность: " << bestPlan.value / 10.0
             << "; состояний: " << statesChecked
             << "; время: "
             << chrono::duration_cast<chrono::microseconds>(elapsed).count() << " мкс\n";

        if (candidates.size() <= 18)
            verifyPlanByBruteForce(candidates, budgetMinutes, bestPlan.value);
    }
};



// CLI-помощники (текстовые команды)
void printHelp() {
    cout << "add/edit ID \"название\" \"описание\" \"категория\" приоритет минуты YYYY-MM-DD new|doing|done "
            "число_зависимостей [ID...]\n"
            "find ID; delete ID; priority ID VALUE; status ID new|doing|done; "
            "list; category ТЕКСТ; filter STATUS; search ТЕКСТ; sort priority|deadline|minutes; next; queue; "
            "plan MINUTES; undo; load PATH; save PATH; help; exit\n";
}

int readIntegerArg(istream& input, const char* errorMessage) {
    int value = 0;
    if (!(input >> value))
        throw runtime_error(errorMessage);
    return value;
}

void runCliCommand(TaskManager& manager, const string& command, const string& argument) {
    istringstream args(argument);

    if (command == "help") {
        printHelp();
    } else if (command == "add" || command == "edit") {
        const Task task = parseTaskFrom(args);
        string extra;
        if (args >> extra)
            throw runtime_error("Лишние данные");
        if (command == "add")
            manager.addTask(task);
        else
            manager.replaceTask(task);
    } else if (command == "find" || command == "delete") {
        const int id = readIntegerArg(args, "Укажите ID");
        if (command == "find")
            printTask(manager.findById(id));
        else
            manager.removeTask(id);
    } else if (command == "priority" || command == "status") {
        const int id = readIntegerArg(args, "Укажите ID");
        Task task = manager.findById(id);
        if (command == "priority")
            task.priority = readIntegerArg(args, "Укажите приоритет");
        else if (!(args >> task.status))
            throw runtime_error("Укажите статус");
        manager.replaceTask(task);
    } else if (command == "list") {
        for (const Task& task : manager.getAllTasks())
            printTask(task);
    } else if (command == "category" || command == "search" || command == "filter") {
        const string field = (command == "filter") ? "status" : command;
        for (const Task& task : manager.filterTasks(field, argument))
            printTask(task);
    } else if (command == "sort") {
        for (const Task& task : manager.getSortedTasks(argument))
            printTask(task);
    } else if (command == "next" || command == "queue") {
        const auto entries = manager.getAvailableTasks(command == "queue");
        if (entries.empty())
            cout << "Нет доступных задач\n";
        for (const HeapEntry& entry : entries) {
            cout << "Ценность: " << entry.value / 10.0 << " | ";
            printTask(manager.findById(entry.id));
        }
    } else if (command == "plan") {
        manager.buildPlan(readIntegerArg(args, "Укажите минуты"));
    } else if (command == "undo") {
        manager.undoLastChange();
    } else if (command == "load") {
        manager.loadFromFile(argument);
    } else if (command == "save") {
        manager.saveToFile(argument);
    } else if (!command.empty()) {
        cout << "Неизвестная команда\n";
    }
}







// Консольное меню
namespace ui {

struct Cancel {};
struct EndOfInput {};

void printHeading(const string& title) {
    cout << "\n  " << title << "\n  " << string(67, '-') << "\n\n";
}

string readUserLine(const string& prompt, const string& fallback = "") {
    cout << "  " << prompt;
    if (!fallback.empty())
        cout << " [" << fallback << "]";
    cout << " > ";

    string line;
    if (!getline(cin, line))
        throw EndOfInput{};

    const size_t firstNonSpace = line.find_first_not_of(" \t\r\n");
    if (firstNonSpace == string::npos)
        return fallback;
    const size_t lastNonSpace = line.find_last_not_of(" \t\r\n");
    line = line.substr(firstNonSpace, lastNonSpace - firstNonSpace + 1);

    if (line == "/")
        throw Cancel{};
    return line;
}

bool parseInteger(const string& text, int& number) {
    istringstream input(text);
    char extra = 0;
    return static_cast<bool>(input >> number) && !(input >> extra);
}

int readNumberInRange(const string& prompt, int low, int high = 0,
                      const string& fallback = "") {
    while (true) {
        int value = 0;
        if (parseInteger(readUserLine(prompt, fallback), value)
            && value >= low
            && (high == 0 || value <= high))
            return value;
        if (high == 0)
            cout << "  Введите целое число больше нуля." << '\n';
        else
            cout << "  Введите целое число от " << low << " до " << high << "." << '\n';
    }
}

bool askConfirmation(const string& question) {
    cout << "  " << question << '\n';
    return readNumberInRange("1  Да    2  Нет", 1, 2, "2") == 1;
}

// setw считает байты. Для выравнивания русских названий считаем символы UTF-8.
string formatCell(const string& text, size_t width) {
    size_t bytes = 0;
    size_t letters = 0;
    size_t lastByte = 0;
    while (bytes < text.size() && letters < width) {
        lastByte = bytes++;
        while (bytes < text.size() && (text[bytes] & 0xC0) == 0x80)
            ++bytes;
        ++letters;
    }
    if (bytes < text.size())
        return text.substr(0, lastByte) + "…";
    return text + string(width - letters, ' ');
}

string formatDateForDisplay(const string& iso) {
    return iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4);
}

string formatStatus(const string& status) {
    if (status == "done")
        return "Готово";
    if (status == "doing")
        return "В работе";
    return "Новая";
}

void showTasks(const vector<Task>& tasks) {
    if (tasks.empty()) {
        cout << "  Задач нет.\n";
        return;
    }
    const time_t now = time(nullptr);

    cout << "  "
         << formatCell("ID", 6)
         << formatCell("Задача", 24)
         << formatCell("Статус", 11)
         << formatCell("Важн.", 7)
         << formatCell("Сроч.", 7)
         << formatCell("Мин.", 9)
         << formatCell("Цен.", 8)
         << "Срок\n";

    for (const Task& task : tasks) {
        const string idText      = to_string(task.id);
        const string minutesText = to_string(task.minutes);
        const int value   = computeEffectiveScore(task, now);          // 10·P
        const int urgency = (value - 5 * task.priority) / 3;           // P2
        const string valueText =
            to_string(value / 10) + "." + to_string(value % 10);       // 23 → "2.3"

        if (idText.size() > 5 || minutesText.size() > 8) {
            cout << "  #" << idText << "  " << task.title << "\n  "
                 << formatStatus(task.status) << "  |  "
                 << task.priority << "/10  |  сроч. " << urgency << "/10  |  "
                 << minutesText << " мин  |  цен. " << valueText << "  |  "
                 << formatDateForDisplay(task.deadline) << "\n";
        } else {
            cout << "  "
                 << formatCell(idText, 6)
                 << formatCell(task.title, 24)
                 << formatCell(formatStatus(task.status), 11)
                 << formatCell(to_string(task.priority), 7)
                 << formatCell(to_string(urgency), 7)
                 << formatCell(minutesText, 9)
                 << formatCell(valueText, 8)
                 << formatDateForDisplay(task.deadline) << '\n';
        }
    }
}

string formatDependencies(const Task& task) {
    string ids;
    for (int id : task.dependencies) {
        if (!ids.empty())
            ids += " ";
        ids += to_string(id);
    }
    return ids;
}

void showTaskDetails(const TaskManager& manager, const Task& task) {
    cout << '\n'
         << "  #" << task.id << "  " << task.title << "\n"
         << "  " << formatStatus(task.status)
         << "  |  " << task.category
         << "  |  " << task.minutes << " мин"
         << "  |  Важность " << task.priority << "/10\n"
         << "  Срок  " << formatDateForDisplay(task.deadline) << '\n';
    if (!task.description.empty())
        cout << "  " << task.description << '\n';
    for (int dependencyId : task.dependencies) {
        const Task& previous = manager.findById(dependencyId);
        cout << "  Сначала  #" << dependencyId << "  " << previous.title
             << "  (" << formatStatus(previous.status) << ")\n";
    }
}

const Task& selectTaskById(const TaskManager& manager, const string& title) {
    printHeading(title);
    if (manager.getAllTasks().empty())
        throw runtime_error("Сначала добавьте задачу через пункт 2.");
    showTasks(manager.getAllTasks());
    cout << '\n';
    while (true) {
        const int id = readNumberInRange("ID задачи   / отмена", 1);
        for (const Task& task : manager.getAllTasks())
            if (task.id == id)
                return task;
        cout << "  Такого ID нет в списке.\n";
    }
}

string selectStatus() {
    const int choice = readNumberInRange("1  Новая    2  В работе    3  Готово", 1, 3);
    return choice == 1 ? "new" : choice == 2 ? "doing" : "done";
}

string promptForDate(const string& current) {
    while (true) {
        string value = readUserLine("Срок (ДД.ММ.ГГГГ)",
                                    current.empty() ? "" : formatDateForDisplay(current));
        if (value.size() == 10 && value[2] == '.' && value[5] == '.')
            value = value.substr(6) + "-" + value.substr(3, 2) + "-" + value.substr(0, 2);
        try {
            parseDeadline(value);
            return value;
        } catch (const runtime_error&) {
            cout << "  Проверьте дату. Пример ввода  25.12.2027\n";
        }
    }
}

void runTaskForm(TaskManager& manager, bool editMode) {
    Task task;
    if (editMode) {
        task = selectTaskById(manager, "ИЗМЕНИТЬ ЗАДАЧУ");
    } else {
        task.id = manager.generateNextId();
        task.status = "new";
        task.priority = 5;
        task.minutes = 30;
        task.category = "Общее";
    }

    printHeading(string(editMode ? "ИЗМЕНЕНИЕ" : "НОВАЯ ЗАДАЧА")
                 + "   /   #" + to_string(task.id));
    cout << "  Enter оставляет значение в скобках. Для отмены введите /.\n";
    if (editMode)
        cout << "  Чтобы очистить описание или зависимости, введите -.\n";
    cout << '\n';

    do {
        task.title = readUserLine("Название", task.title);
        if (task.title.empty())
            cout << "  Укажите название задачи.\n";
    } while (task.title.empty());

    task.description = readUserLine("Описание (необязательно)", task.description);
    if (task.description == "-")
        task.description.clear();

    task.category = readUserLine("Категория", task.category);
    task.priority = readNumberInRange("Важность (0–10)", 0, 10, to_string(task.priority));
    task.minutes  = readNumberInRange("Длительность в минутах", 1, 0, to_string(task.minutes));
    task.deadline = promptForDate(task.deadline);

    while (true) {
        try {
            const size_t minSizeForDeps = editMode ? 1u : 0u;
            if (manager.getAllTasks().size() > minSizeForDeps) {
                cout << "\n  Что нужно закончить раньше? Введите ? для просмотра задач.\n";
                const string idsText = readUserLine("ID через пробел (можно пропустить)",
                                                    formatDependencies(task));
                if (idsText == "?") {
                    showTasks(manager.getAllTasks());
                    continue;
                }
                task.dependencies.clear();
                istringstream input(idsText == "-" ? "" : idsText);
                string token;
                while (input >> token) {
                    int id = 0;
                    if (!parseInteger(token, id) || id <= 0 || id == task.id)
                        throw runtime_error("Укажите ID других задач через пробел");
                    manager.findById(id);
                    if (find(task.dependencies.begin(), task.dependencies.end(), id)
                        == task.dependencies.end())
                        task.dependencies.push_back(id);
                }
            }
            if (editMode)
                manager.replaceTask(task);
            else
                manager.addTask(task);
            return;
        } catch (const runtime_error& error) {
            if (manager.getAllTasks().size() <= (editMode ? 1u : 0u))
                throw;
            cout << "  " << error.what() << ". Проверьте зависимости.\n";
            task.dependencies.clear();
        }
    }
}

void browseTaskList(const TaskManager& manager, const vector<Task>& tasks) {
    showTasks(tasks);
    if (!tasks.empty()) {
        const string input = readUserLine("\n  ID для просмотра   /   Enter в меню");
        if (input.empty())
            return;
        int id = 0;
        if (!parseInteger(input, id))
            throw runtime_error("Введите числовой ID задачи.");
        showTaskDetails(manager, manager.findById(id));
    }
    readUserLine("\n  Enter в меню");
}

void runSearchMenu(const TaskManager& manager) {
    printHeading("ПОИСК И СОРТИРОВКА");
    cout << "  1  Поиск по названию и описанию\n"
         << "  2  Категория\n"
         << "  3  Статус\n\n"
         << "  4  Сначала важные\n"
         << "  5  Сначала срочные\n"
         << "  6  Сначала короткие\n\n";

    const int mode = readNumberInRange("Выберите пункт   / отмена", 1, 6);
    vector<Task> result;
    if (mode == 1)
        result = manager.filterTasks("search", readUserLine("Текст с учётом регистра"));
    else if (mode == 2)
        result = manager.filterTasks("category", readUserLine("Название категории"));
    else if (mode == 3)
        result = manager.filterTasks("status", selectStatus());
    else
        result = manager.getSortedTasks(mode == 4 ? "priority"
                                                  : mode == 5 ? "deadline" : "minutes");

    printHeading("РЕЗУЛЬТАТЫ   /   " + to_string(result.size()));
    browseTaskList(manager, result);
}

void printMenuRow(const string& first, const string& second) {
    cout << "  " << formatCell(first, 34) << second << '\n';
}

void printDashboard(const TaskManager& manager, const string& path, bool changed) {
    printHeading("ПЛАНИРОВЩИК ЗАДАЧ");

    const size_t total = manager.getAllTasks().size();
    size_t done = 0;
    size_t doing = 0;
    for (const Task& task : manager.getAllTasks()) {
        if (task.status == "done")
            ++done;
        if (task.status == "doing")
            ++doing;
    }
    const size_t filled = total ? 20 * done / total : 0;
    cout << "  [" << string(filled, '#') << string(20 - filled, '.') << "]"
         << "  Готово " << done << " из " << total
         << "    В работе " << doing
         << "    Новых " << total - done - doing << "\n\n";

    const auto nextTasks = manager.getAvailableTasks(false);
    if (!nextTasks.empty()) {
        const Task& task = manager.findById(nextTasks.front().id);
        cout << "  Далее  #" << task.id << "  " << task.title
             << "  /  " << task.minutes << " мин"
             << "  /  до " << formatDateForDisplay(task.deadline) << '\n';
    } else {
        cout << (total
                     ? "  Все задачи выполнены.\n"
                     : "  Нажмите 2, чтобы добавить первую задачу.\n");
    }
    cout << '\n';

    printMenuRow(" 1  Все задачи",         " 7  Очередь доступных задач");
    printMenuRow(" 2  Добавить задачу",    " 8  Удалить задачу");
    printMenuRow(" 3  Изменить статус",    " 9  Отменить изменение");
    printMenuRow(" 4  Редактировать",      "10  Сохранить");
    printMenuRow(" 5  Поиск и сортировка", "11  Открыть файл");
    printMenuRow(" 6  Составить план",     " 0  Выход");

    cout << "\n  " << path;
    if (changed)
        cout << "   * Есть несохранённые изменения";
    cout << "\n  /  Отмена действия     help  Список команд\n\n";
}

string buildSnapshot(const TaskManager& manager) {
    ostringstream output;
    for (const Task& task : manager.getAllTasks())
        printTask(task, output);
    return output.str();
}

void runInteractiveMenu(TaskManager& manager, string path, string notice) {
    manager.resetHistory();
    string savedSnapshot = buildSnapshot(manager);
    bool knownFile = notice.empty();

    while (true) {
        const bool changed = savedSnapshot != buildSnapshot(manager);
        printDashboard(manager, path, changed);
        if (!notice.empty()) {
            cout << "  " << notice << "\n\n";
            notice.clear();
        }

        try {
            const string line = readUserLine("Номер или команда");
            if (line.empty())
                continue;

            istringstream input(line);
            string command;
            string argument;
            input >> command;
            getline(input >> ws, argument);

            const bool exiting = command == "0" || command == "exit";
            if (exiting && changed) {
                cout << "\n  Остались несохранённые изменения.\n";
                const int choice = readNumberInRange(
                    "1  Сохранить и выйти    2  Выйти без сохранения    3  Назад",
                    1, 3, "3");
                if (choice == 3)
                    continue;
                if (choice == 1)
                    command = "10";
                else
                    return;
            } else if (exiting) {
                return;
            }

            if (command == "1") {
                printHeading("ВСЕ ЗАДАЧИ");
                browseTaskList(manager, manager.getAllTasks());
            } else if (command == "2" || command == "4") {
                runTaskForm(manager, command == "4");
                notice = command == "2" ? "Задача добавлена." : "Задача обновлена.";
            } else if (command == "3") {
                Task task = selectTaskById(manager, "ИЗМЕНИТЬ СТАТУС");
                showTaskDetails(manager, task);
                task.status = selectStatus();
                if (task.status != "new") {
                    for (int dependencyId : task.dependencies) {
                        if (manager.findById(dependencyId).status != "done") {
                            const Task& dependency = manager.findById(dependencyId);
                            throw runtime_error(
                                "Сначала завершите задачу #" + to_string(dependencyId)
                                + " «" + dependency.title + "».");
                        }
                    }
                }
                manager.replaceTask(task);
                notice = "Статус обновлён.  #" + to_string(task.id)
                       + "  " + formatStatus(task.status);
            } else if (command == "5") {
                runSearchMenu(manager);
            } else if (command == "6") {
                printHeading("ПЛАН НА ДЕНЬ");
                const int minutes = readNumberInRange(
                    "Сколько минут есть на задачи?   / отмена", 0, 100000, "90");
                cout << '\n';
                manager.buildPlan(minutes, true);
                readUserLine("\n  Enter в меню");
            } else if (command == "7") {
                printHeading("МОЖНО НАЧАТЬ СЕЙЧАС");
                vector<Task> ready;
                for (const HeapEntry& entry : manager.getAvailableTasks(true))
                    ready.push_back(manager.findById(entry.id));
                browseTaskList(manager, ready);
            } else if (command == "8" || command == "delete") {
                istringstream args(argument);
                const int id = command == "8"
                                   ? selectTaskById(manager, "УДАЛИТЬ ЗАДАЧУ").id
                                   : readIntegerArg(args, "Укажите ID");
                const Task& task = manager.findById(id);
                for (const Task& other : manager.getAllTasks()) {
                    if (find(other.dependencies.begin(), other.dependencies.end(), id)
                        != other.dependencies.end()) {
                        throw runtime_error(
                            "Удаление невозможно. От задачи зависит #" + to_string(other.id)
                            + " «" + other.title + "».");
                    }
                }
                if (!askConfirmation("Удалить #" + to_string(id) + " «" + task.title + "»?"))
                    throw Cancel{};
                manager.removeTask(id);
                notice = "Задача удалена. Пункт 9 вернёт её.";
            } else if (command == "9" || command == "undo") {
                manager.undoLastChange();
                notice = "Последнее изменение отменено.";
            } else if (command == "10" || command == "save") {
                const string target = argument.empty()
                                          ? readUserLine("Сохранить в файл", path)
                                          : argument;
                if ((!knownFile || target != path)
                    && ifstream(target).is_open()
                    && !askConfirmation("Файл уже существует. Заменить его?"))
                    throw Cancel{};
                manager.saveToFile(target);
                path = target;
                knownFile = true;
                savedSnapshot = buildSnapshot(manager);
                notice = "Сохранено в " + path;
                if (exiting)
                    return;
            } else if (command == "11" || command == "load") {
                const string target = argument.empty()
                                          ? readUserLine("Открыть файл", path)
                                          : argument;
                if (changed
                    && !askConfirmation("Открыть другой список без сохранения изменений?"))
                    throw Cancel{};
                manager.loadFromFile(target);
                path = target;
                knownFile = true;
                savedSnapshot = buildSnapshot(manager);
                notice = "Открыт файл " + path;
            } else {
                runCliCommand(manager, command, argument);
                if (command == "add" || command == "edit"
                    || command == "priority" || command == "status")
                    notice = "Изменения внесены.";
                else
                    readUserLine("\n  Enter в меню");
            }
        } catch (const Cancel&) {
            notice = "Действие отменено.";
        } catch (const exception& error) {
            notice = string("Ошибка: ") + error.what();
        }
    }
}

} // namespace ui

// ---------------------------------------------------------------------------
// Точка входа
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
    // В консоли Windows включаем UTF-8 для русского текста.
    system("chcp 65001 > nul");

    bool useMenu = true;
    string path = "tasks.txt";
    for (int i = 1; i < argc; ++i) {
        const string argument = argv[i];
        if (argument == "--menu")
            useMenu = true;
        else if (argument == "--cli")
            useMenu = false;
        else
            path = argument;
    }

    TaskManager manager;
    string notice;
    try {
        manager.loadFromFile(path);
    } catch (const exception& error) {
        notice = string(error.what()) + " (" + path + "). Список пока пуст.";
        if (!useMenu)
            cout << error.what() << '\n';
    }

    if (useMenu) {
        try {
            ui::runInteractiveMenu(manager, path, notice);
        } catch (const ui::EndOfInput&) {
            return 0;
        }
        cout << "\n  До встречи!\n";
        return 0;
    }

    printHelp();
    string line;
    while (cout << "> " && getline(cin, line)) {
        istringstream input(line);
        string command;
        string argument;
        input >> command;
        if (command == "exit")
            break;
        getline(input >> ws, argument);
        try {
            runCliCommand(manager, command, argument);
        } catch (const exception& error) {
            cout << "Ошибка: " << error.what() << '\n';
        }
    }
    return 0;
}