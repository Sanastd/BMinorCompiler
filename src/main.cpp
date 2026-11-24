#include "common/Diagnostics.hpp"
#include "lexer/Lexer.hpp"
#include "parser/Parser.hpp"
#include "ast/ASTPrinter.hpp"
#include "highlighter/SyntaxHighlighter.hpp"
#include "highlighter/ANSIRenderer.hpp"
#include "highlighter/HTMLRenderer.hpp"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

void printUsage(const char* progName) {
    std::cout << "B-Minor Compiler Front-End & Syntax Highlighter (Phase 1)\n"
              << "Usage: " << progName << " <input.bminor> [options]\n\n"
              << "Options:\n"
              << "  --ansi              Print ANSI syntax-highlighted source to stdout (default)\n"
              << "  --html <output>     Export standalone HTML syntax-highlighted file\n"
              << "  --tokens            Print token stream with source locations\n"
              << "  --ast               Print Abstract Syntax Tree\n"
              << "  --help, -h          Display this help message\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string inputFile;
    std::string htmlOutputFile;
    bool flagAnsi = false;
    bool flagHtml = false;
    bool flagTokens = false;
    bool flagAst = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--ansi") {
            flagAnsi = true;
        } else if (arg == "--html") {
            flagHtml = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                htmlOutputFile = argv[++i];
            } else {
                std::cerr << "Error: --html requires an output file path\n";
                return 1;
            }
        } else if (arg == "--tokens") {
            flagTokens = true;
        } else if (arg == "--ast") {
            flagAst = true;
        } else if (arg[0] == '-') {
            std::cerr << "Error: Unknown option '" << arg << "'\n";
            printUsage(argv[0]);
            return 1;
        } else {
            if (inputFile.empty()) {
                inputFile = arg;
            } else {
                std::cerr << "Error: Multiple input files specified: '" << inputFile << "' and '" << arg << "'\n";
                return 1;
            }
        }
    }

    if (inputFile.empty()) {
        std::cerr << "Error: No input file specified\n";
        printUsage(argv[0]);
        return 1;
    }

    // Default to --ansi if no specific output mode is chosen
    if (!flagAnsi && !flagHtml && !flagTokens && !flagAst) {
        flagAnsi = true;
    }

    // Read input file
    std::ifstream file(inputFile);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file '" << inputFile << "'\n";
        return 1;
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    std::string sourceCode = ss.str();
    file.close();

    // Diagnostics engine
    bminor::DiagnosticEngine diag;

    // 1. Lexical Analysis
    bminor::Lexer lexer(sourceCode, inputFile, diag);
    std::vector<bminor::Token> allTokens = lexer.tokenize();

    if (flagTokens) {
        std::cout << "=== Token Stream (" << allTokens.size() << " tokens) ===\n";
        for (const auto& tok : allTokens) {
            std::cout << tok.toString() << "\n";
        }
    }

    // 2. Syntactic Analysis (Parser)
    // Filter trivia tokens for the parser
    std::vector<bminor::Token> filteredTokens;
    filteredTokens.reserve(allTokens.size());
    for (const auto& tok : allTokens) {
        if (!tok.isTrivia()) {
            filteredTokens.push_back(tok);
        }
    }

    bminor::Parser parser(std::move(filteredTokens), diag);
    std::unique_ptr<bminor::Program> ast = parser.parseProgram();

    if (flagAst && ast) {
        std::cout << "=== Abstract Syntax Tree ===\n";
        bminor::ASTPrinter printer(std::cout);
        printer.print(*ast);
    }

    // 3. Syntax Highlighting
    if (flagAnsi || flagHtml) {
        bminor::SyntaxHighlighter highlighter;
        std::vector<bminor::HighlightedSpan> spans = highlighter.highlight(allTokens, ast.get());

        if (flagAnsi) {
            bminor::ANSIRenderer ansiRenderer;
            ansiRenderer.render(spans, std::cout);
            std::cout << "\n";
        }

        if (flagHtml) {
            bminor::HTMLRenderer htmlRenderer;
            std::ofstream htmlOut(htmlOutputFile);
            if (!htmlOut.is_open()) {
                std::cerr << "Error: Could not open output file '" << htmlOutputFile << "' for writing\n";
                return 1;
            }
            htmlRenderer.render(spans, htmlOut, inputFile);
            htmlOut.close();
            std::cout << "HTML syntax highlighted report written to: " << htmlOutputFile << "\n";
        }
    }

    // Print diagnostics to stderr with source context
    if (diag.hasErrors() || diag.warningCount() > 0) {
        diag.printAll(std::cerr, sourceCode);
    }

    return diag.hasErrors() ? 1 : 0;
}
