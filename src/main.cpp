#include "ast/ASTPrinter.hpp"
#include "common/Diagnostics.hpp"
#include "highlighter/ANSIRenderer.hpp"
#include "highlighter/HTMLRenderer.hpp"
#include "highlighter/SyntaxHighlighter.hpp"
#include "intellisense/IntelliSenseEngine.hpp"
#include "lexer/Lexer.hpp"
#include "parser/Parser.hpp"
#include "semantic/SemanticAnalyzer.hpp"
#include "semantic/SymbolTable.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

void printUsage(const char* progName) {
    std::cout << "B-Minor Compiler Front-End, Semantic Analyzer & IntelliSense Engine (Phase 1 + 2)\n"
              << "Usage: " << progName << " <input.bminor> [options]\n\n"
              << "Phase 1 Options:\n"
              << "  --ansi                    Print ANSI syntax-highlighted source to stdout (default)\n"
              << "  --html <output>           Export standalone HTML syntax-highlighted file\n"
              << "  --tokens                  Print token stream with source locations\n"
              << "  --ast                     Print Abstract Syntax Tree (with types/symbols if checked)\n\n"
              << "Phase 2 Options:\n"
              << "  --check, --semantic       Run semantic analysis and strict type checking\n"
              << "  --symbols                 Run semantic analysis and print hierarchical symbol table\n"
              << "  --diagnostics-json        Emit all diagnostics (Lexer/Parser/Semantic) as JSON\n"
              << "  --complete <line>:<col>   Context-aware auto-completion at 1-indexed line:col\n"
              << "  --hover <line>:<col>      Scope-aware hover information at 1-indexed line:col\n"
              << "  --json                    Format --complete / --hover output as JSON\n\n"
              << "General:\n"
              << "  --help, -h                Display this help message\n";
}

bool parseLineCol(const std::string& spec, size_t& outLine, size_t& outCol) {
    size_t colonPos = spec.find(':');
    if (colonPos == std::string::npos || colonPos == 0 || colonPos + 1 >= spec.size()) {
        return false;
    }
    try {
        size_t pos1 = 0;
        size_t pos2 = 0;
        long long lineVal = std::stoll(spec.substr(0, colonPos), &pos1);
        long long colVal = std::stoll(spec.substr(colonPos + 1), &pos2);
        if (pos1 != colonPos || pos2 != spec.size() - colonPos - 1) {
            return false;
        }
        if (lineVal <= 0 || colVal <= 0) {
            return false;
        }
        outLine = static_cast<size_t>(lineVal);
        outCol = static_cast<size_t>(colVal);
        return true;
    } catch (...) {
        return false;
    }
}

} // anonymous namespace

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

    bool flagCheck = false;
    bool flagSymbols = false;
    bool flagDiagnosticsJson = false;
    bool flagComplete = false;
    bool flagHover = false;
    bool flagJson = false;

    size_t completeLine = 1;
    size_t completeCol = 1;
    size_t hoverLine = 1;
    size_t hoverCol = 1;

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
        } else if (arg == "--check" || arg == "--semantic") {
            flagCheck = true;
        } else if (arg == "--symbols") {
            flagSymbols = true;
        } else if (arg == "--diagnostics-json") {
            flagDiagnosticsJson = true;
        } else if (arg == "--complete") {
            flagComplete = true;
            if (i + 1 < argc) {
                if (!parseLineCol(argv[++i], completeLine, completeCol)) {
                    std::cerr << "Error: --complete requires <line>:<col> (1-indexed positive integers)\n";
                    return 1;
                }
            } else {
                std::cerr << "Error: --complete requires <line>:<col>\n";
                return 1;
            }
        } else if (arg == "--hover") {
            flagHover = true;
            if (i + 1 < argc) {
                if (!parseLineCol(argv[++i], hoverLine, hoverCol)) {
                    std::cerr << "Error: --hover requires <line>:<col> (1-indexed positive integers)\n";
                    return 1;
                }
            } else {
                std::cerr << "Error: --hover requires <line>:<col>\n";
                return 1;
            }
        } else if (arg == "--json") {
            flagJson = true;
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

    // Default to --ansi if no explicit action mode is chosen
    if (!flagAnsi && !flagHtml && !flagTokens && !flagAst &&
        !flagCheck && !flagSymbols && !flagDiagnosticsJson &&
        !flagComplete && !flagHover) {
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
    std::vector<bminor::Token> filteredTokens;
    filteredTokens.reserve(allTokens.size());
    for (const auto& tok : allTokens) {
        if (!tok.isTrivia()) {
            filteredTokens.push_back(tok);
        }
    }

    bminor::Parser parser(std::move(filteredTokens), diag);
    std::unique_ptr<bminor::Program> ast = parser.parseProgram();

    // 3. Semantic Analysis & Symbol Table (Phase 2)
    const bool needsSemanticDiagnostics = flagCheck || flagSymbols || flagDiagnosticsJson;
    const bool needsIntelliSense = flagComplete || flagHover;
    const bool needsHighlighting = flagAnsi || flagHtml;

    bminor::SymbolTable symbolTable;
    if (ast) {
        if (needsSemanticDiagnostics) {
            bminor::SemanticAnalyzer analyzer(symbolTable, diag);
            analyzer.analyze(*ast);
        } else if (needsIntelliSense || needsHighlighting) {
            // Populate SymbolTable & AST bindings without emitting semantic diagnostics
            // during pure Phase 1 highlighting or incomplete-code IDE queries.
            bminor::DiagnosticEngine silentDiag;
            bminor::SemanticAnalyzer analyzer(symbolTable, silentDiag);
            analyzer.analyze(*ast);
        }
    }

    if (flagAst && ast) {
        std::cout << "=== Abstract Syntax Tree ===\n";
        bminor::ASTPrinter printer(std::cout, needsSemanticDiagnostics);
        printer.print(*ast);
    }

    if (flagSymbols) {
        std::cout << "=== Symbol Table ===\n";
        symbolTable.print(std::cout);
    }

    // 4. IntelliSense Engine (Auto-Completion & Hover)
    if (needsIntelliSense) {
        bminor::IntelliSenseEngine engine(sourceCode, inputFile, allTokens, ast.get(), symbolTable);
        if (flagComplete) {
            auto items = engine.complete(completeLine, completeCol);
            bminor::IntelliSenseEngine::printCompletions(items, std::cout, flagJson);
        }
        if (flagHover) {
            auto info = engine.hover(hoverLine, hoverCol);
            bminor::IntelliSenseEngine::printHover(info, std::cout, flagJson);
        }
    }

    // 5. Syntax Highlighting (Phase 1, enhanced with resolved symbols when available)
    if (needsHighlighting) {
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

    // 6. Diagnostics Emission & Exit Code
    if (flagDiagnosticsJson) {
        diag.printJson(std::cout);
        return diag.hasErrors() ? 1 : 0;
    }

    const bool pureIdeQuery = needsIntelliSense && !needsSemanticDiagnostics &&
                              !flagAnsi && !flagHtml && !flagTokens && !flagAst;
    if (pureIdeQuery) {
        return 0;
    }

    if (diag.hasDiagnostics()) {
        diag.printAll(std::cerr, sourceCode);
    }

    return diag.hasErrors() ? 1 : 0;
}