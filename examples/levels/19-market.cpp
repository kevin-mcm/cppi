// What the farm sold today: a set forgets the repeated names, and a map counts them.
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

std::string_view first_word(std::string_view text) {
    return text.substr(0, text.find(' '));
}

int main() {
    const std::vector<std::string> sales = {"corn 3", "milk 1", "corn 2", "eggs 12", "milk 4"};
    std::set<std::string_view> names;
    std::map<std::string, int> units;
    for (const std::string& sale : sales) {
        const std::string_view name = first_word(sale);
        names.insert(name);
        units[std::string(name)] += std::stoi(sale.substr(name.size()));
    }
    std::cout << names.size() << " products\n";
    for (const auto& [name, count] : units) {
        std::cout << name << ": " << count << '\n';
    }
}
