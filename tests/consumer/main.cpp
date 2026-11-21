// A minimal consumer: includes the public header and uses the public types.
// Exits nonzero if any result is not what the requirements say.
#include <gyldan/json/json.h>

#include <cstdlib>
#include <iostream>
#include <optional>

int main() {
    using gyldan::json::Document;
    using gyldan::json::Kind;
    using gyldan::json::ParseError;
    using gyldan::json::SyntaxFault;

    const Document document =
        Document::parse(R"({"big": 123456789012345678901234567890, "real": 2.50, "list": [true]})");
    const auto root = document.root().as_object();
    const auto big = root.find("big");
    const auto real = root.find("real");
    const auto list = root.find("list");
    bool correct = big && real && list &&
                   big->as_integer().to_string() == "123456789012345678901234567890" &&
                   real->as_real().value() == 2.5 && real->as_real().text() == "2.50" &&
                   list->kind() == Kind::array && (*list->as_array().begin()).as_bool();

    try {
        Document::parse("[1,]");
        correct = false;
    } catch (const ParseError &error) {
        correct = correct && error.fault() == SyntaxFault::trailing_comma;
    }

    if (!correct) {
        std::cerr << "gyldan::json gave an unexpected result\n";
        return EXIT_FAILURE;
    }
    std::cout << big->as_integer().to_string() << "\n";
    return EXIT_SUCCESS;
}
