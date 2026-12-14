#include "vfs.hpp"
#include <iostream>
#include <cassert>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

using namespace vfs;

// Возвращает true, если f() бросил std::invalid_argument.
template <class F>
bool throws_invalid(F f) {
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// ---------- Группа 1: интерфейс (проверяется при компиляции) ----------
static_assert(std::is_abstract<Entry>::value, "Entry must be abstract");
static_assert(std::has_virtual_destructor<Entry>::value, "Entry needs virtual dtor");
static_assert(std::is_base_of<Entry, File>::value, "File must derive from Entry");
static_assert(std::is_base_of<Entry, Directory>::value, "Directory must derive from Entry");
static_assert(!std::is_copy_assignable<File>::value, "File assignment is deleted");
static_assert(!std::is_copy_assignable<Directory>::value, "Directory assignment is deleted");

void test_interface() {
    Directory d("d");
    const Directory& cd = d;
    static_assert(std::is_same<decltype(d.find("x")), Entry*>::value, "non-const find");
    static_assert(std::is_same<decltype(cd.find("x")), const Entry*>::value, "const find");
}

// ---------- Группа 2: базовые операции ----------
void test_basic() {
    File f("a.txt", "123");
    assert(f.name() == "a.txt");
    assert(f.content() == "123");
    assert(f.size() == 3);

    File empty("e");
    assert(empty.size() == 0);

    f.write("hello");
    assert(f.content() == "hello");
    assert(f.size() == 5);

    File binary("raw", std::string("a\0b", 3));
    assert(binary.size() == 3);

    Directory d("d");
    assert(d.count() == 0);
    assert(d.size() == 0);
    d.add(std::make_unique<File>("x", "12"));
    assert(d.count() == 1);
    assert(d.find("x") != nullptr);
    assert(d.find("nope") == nullptr);
    assert(!d.remove("nope"));
    assert(d.remove("x"));
    assert(d.count() == 0);

    // регистр различается
    d.add(std::make_unique<File>("data"));
    d.add(std::make_unique<File>("Data"));
    assert(d.count() == 2);
}

// ---------- Группа 3: вложенность ----------
void test_nesting() {
    Directory root("root");
    root.add(std::make_unique<File>("a.txt", "123"));
    auto sub = std::make_unique<Directory>("docs");
    Directory* sub_raw = sub.get();
    sub->add(std::make_unique<File>("b.txt", "45"));
    root.add(std::move(sub));
    assert(root.size() == 5);
    assert(root.find("b.txt") == nullptr);  // поиск не рекурсивный

    // изменение вложенного файла отражается на размерах всех родителей
    File* b = dynamic_cast<File*>(sub_raw->find("b.txt"));
    assert(b != nullptr);
    b->write("0123456789");
    assert(sub_raw->size() == 10);
    assert(root.size() == 13);

    // удаление поддерева
    assert(root.remove("docs"));
    assert(root.size() == 3);
}

// ---------- Группа 4: копирование ----------
void test_copy() {
    Directory root("root");
    root.add(std::make_unique<File>("a.txt", "123"));
    auto sub = std::make_unique<Directory>("docs");
    sub->add(std::make_unique<File>("b.txt", "45"));
    root.add(std::move(sub));

    Directory copy(root);
    assert(copy.size() == 5);
    assert(copy.find("a.txt") != root.find("a.txt"));  // у копии свои адреса

    // изменяем и удаляем в копии: оригинал не меняется
    dynamic_cast<File*>(copy.find("a.txt"))->write("changed");
    assert(dynamic_cast<File*>(root.find("a.txt"))->content() == "123");
    assert(copy.remove("docs"));
    assert(root.find("docs") != nullptr);
    assert(root.size() == 5);

    // clone сохраняет динамические типы
    auto cloned = root.clone();
    Directory* cd = dynamic_cast<Directory*>(cloned.get());
    assert(cd != nullptr);
    assert(cd->size() == 5);
    assert(dynamic_cast<File*>(cd->find("a.txt")) != nullptr);
    assert(dynamic_cast<Directory*>(cd->find("docs")) != nullptr);
}

// ---------- Группа 5: ошибки и память ----------
void test_errors() {
    assert(throws_invalid([] { File f(""); }));
    assert(throws_invalid([] { File f(".."); }));
    assert(throws_invalid([] { File f("a/b"); }));
    assert(throws_invalid([] { File f("a\\b"); }));
    assert(throws_invalid([] { File f(std::string("a\0b", 3)); }));
    assert(throws_invalid([] { Directory d("."); }));

    Directory d("d");
    d.add(std::make_unique<File>("x", "12"));
    assert(throws_invalid([&] { d.add(nullptr); }));
    assert(throws_invalid([&] { d.add(std::make_unique<File>("x", "other")); }));
    assert(throws_invalid([&] { d.add(std::make_unique<Directory>("x")); }));

    // после отказов каталог не изменился
    assert(d.count() == 1);
    assert(d.size() == 2);
}

int main() {
    test_interface();
    test_basic();
    test_nesting();
    test_copy();
    test_errors();

    std::cout << "ALL TESTS PASSED\n";
    return 0;
}