#include "vfs.hpp"

#include <stdexcept>
#include <utility>

namespace vfs {

namespace {
std::string checked_name(std::string name) {// проверяет имя; бросает invalid_argument, если оно недопустимо
    if (name.empty() || name == "." || name == "..") {// пустое, "." и ".." запрещены
        throw std::invalid_argument("invalid entry name");
    }
    if (name.find_first_of(std::string("/\\\0", 3)) != std::string::npos) {// есть ли запрещённый символ: / \ или \0
        throw std::invalid_argument("invalid character in entry name");
    }
    return name;
}
} // namespace

Entry::Entry(std::string name) : name_(checked_name(std::move(name))) {}// сохраняем имя, предварительно проверив

const std::string& Entry::name() const noexcept { return name_; }// отдаём имя без копирования


//File
File::File(std::string name, std::string content) //создаём объект файл
    : Entry(std::move(name)), content_(std::move(content)) {}

const std::string& File::content() const noexcept { return content_; }

void File::write(std::string content) { content_ = std::move(content); }

std::size_t File::size() const noexcept { return content_.size(); }

std::unique_ptr<Entry> File::clone() const {
    return std::make_unique<File>(*this);
}

//Directory
//первый Directory говорит что метод принадлежит классу Directory
//второй Directory является, именем самогу метода.
Directory::Directory(std::string name) : Entry(std::move(name)) {} 

Directory::Directory(const Directory& other) : Entry(other) {
    children_.reserve(other.children_.size());//заранее выделить память в векторе children_
    for (const auto& child : other.children_) { //range-based под детям оригинала)
        children_.push_back(child->clone());
    }
}

void Directory::add(std::unique_ptr<Entry> entry) {
    if (!entry) {
        throw std::invalid_argument("null entry");
    }
    if (find(entry->name()) != nullptr) {
        throw std::invalid_argument("duplicate name");
    }
    children_.push_back(std::move(entry));
}

Entry* Directory::find(const std::string& name) noexcept {
    for (auto& child : children_) {
        if (child->name() == name) {
            return child.get();
        }
    }
    return nullptr;
}

const Entry* Directory::find(const std::string& name) const noexcept {
    for (const auto& child : children_) {
        if (child->name() == name) {
            return child.get();
        }
    }
    return nullptr;
}

bool Directory::remove(const std::string& name) noexcept { //метод каталога который, который удаляет ребенка по имени.
    for (auto it = children_.begin(); it != children_.end(); ++it) {
        if ((*it)->name() == name) {
            children_.erase(it);
            return true;
        }
    }
    return false; //вернём false если ребёнка по имени не нашёл.
}

std::size_t Directory::count() const noexcept { return children_.size(); }

std::size_t Directory::size() const noexcept {
    std::size_t total = 0;
    for (const auto& child : children_) {
        total += child->size();
    }
    return total;
}

std::unique_ptr<Entry> Directory::clone() const {
    return std::make_unique<Directory>(*this);
}

} // namespace vfs