#include "vfs.hpp"
#include <iostream>
#include <stdexcept>

int main() {
    vfs::File f("a.txt", "123");
    std::cout << f.name() << " " << f.size() << "\n";// a.txt 3
    f.write("hello");
    std::cout << f.size() << "\n";// 5
    std::unique_ptr<vfs::Entry> p = f.clone();
    std::cout << p->name() << " " << p->size() << "\n";// a.txt 5
    try { vfs::File bad("a/b"); } catch (const std::invalid_argument&) { std::cout << "ok\n"; }
    vfs::Directory root("root");
    root.add(std::make_unique<vfs::File>("a.txt", "123"));
    auto sub = std::make_unique<vfs::Directory>("docs");
    sub->add(std::make_unique<vfs::File>("b.txt", "45")); //у объекта, на который указывает sub вызови метод add
    root.add(std::move(sub));
    std::cout << root.size() << " " << root.count() << "\n"; // 5 2

    vfs::Directory copy(root);
    copy.remove("docs");
    std::cout << copy.size() << " " << root.size() << "\n"; // 3 5
}

//сборка
//g++ -std=c++17 -Wall -Wextra -Wpedantic vfs.cpp tests.cpp -o tests && ./tests