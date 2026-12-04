#include <zakayo/output/console.hpp>
#include <zakayo/database/database_manager.hpp>
#include <zakayo/diagnostics/error.hpp>
#include <zakayo/parser/parser.hpp>

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

std::ifstream openScript(int argumentCount, char* arguments[]) {
    if (argumentCount < 2) {
        throw zakayo::RuntimeException(zakayo::RuntimeError::FileNotProvided, 0, 0, "", "");
    }

    const std::string_view scriptPath = arguments[1];

    if (!scriptPath.ends_with(".zk")) {
        throw zakayo::RuntimeException(zakayo::RuntimeError::InvalidFileExtension, 0, 0, scriptPath,
                                       ".zk");
    }

    const std::string scriptFilename(scriptPath);
    std::ifstream script(scriptFilename);

    if (!script) {
        throw zakayo::RuntimeException(zakayo::RuntimeError::FileNotFound, 0, 0, scriptPath, "");
    }

    return script;
}

} // namespace

int main(int argumentCount, char* arguments[]) {
    std::ifstream script;

    try {
        script = openScript(argumentCount, arguments);
    }
    catch (const zakayo::ZakayoException& error) {
        zakayo::err() << error.what();
        return 1;
    }

    zakayo::DatabaseManager databaseManager;

    std::string command;
    char character = '\0';
    int currentLine = 1;
    int commandStartLine = 1;

    while (script.get(character)) {
        if (character == '\n')
            ++currentLine;

        if (character == '-' && script.peek() == '-') {
            while (script.get(character) && character != '\n') {
            }

            ++currentLine;
            commandStartLine = currentLine;
            continue;
        }

        command += character;

        if (character != ';')
            continue;

        try {
            zakayo::Parser parser(command, commandStartLine);
            parser.parse(databaseManager);
        }
        catch (const zakayo::ZakayoException& error) {
            zakayo::err() << error.what() << "\n";
            return 1;
        }

        command.clear();
        commandStartLine = currentLine;
    }

    return 0;
}
