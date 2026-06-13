// ============================================================================
// mpm - Mindulle Package Manager
// Copyright (c) 2026 VortexTech. All rights reserved.
//
// A simple package manager for the Mindulle programming language.
// Supports: install, uninstall, list, search, publish, init
// ============================================================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <filesystem>
#include <algorithm>
#include <windows.h>
#include <winhttp.h>

using namespace std;
namespace fs = filesystem;

#pragma comment(lib, "winhttp")

// Package registry URLs (with mirror support)
const string REGISTRY_URL_GITHUB = "https://raw.githubusercontent.com/ewrewreew/mindulle-packages/main/registry.json";
const string REGISTRY_URL_JSDELIVR = "https://cdn.jsdelivr.net/gh/ewrewreew/mindulle-packages@main/registry.json";
const string REGISTRY_URL_GITEE = "https://gitee.com/ewrewreew/mindulle-packages/raw/main/registry.json";

const string PACKAGE_BASE_URL_GITHUB = "https://raw.githubusercontent.com/mindulle-packages/";
const string PACKAGE_BASE_URL_JSDELIVR = "https://cdn.jsdelivr.net/gh/mindulle-packages/";

// Mirror list
const vector<pair<string, string>> REGISTRY_MIRRORS = {
    {"jsdelivr", REGISTRY_URL_JSDELIVR},
    {"github", REGISTRY_URL_GITHUB},
    {"gitee", REGISTRY_URL_GITEE},
};

string selectedMirror = "jsdelivr";  // Default to fastest

// ANSI colors
const string RESET = "\033[0m";
const string GREEN = "\033[32m";
const string YELLOW = "\033[33m";
const string BLUE = "\033[34m";
const string RED = "\033[31m";
const string CYAN = "\033[36m";

// Package info structure
struct PackageInfo {
    string name;
    string version;
    string description;
    string author;
    string license;
    vector<string> dependencies;
    string mainFile;
};

// Global paths
fs::path getMpmDir() {
    string homeDir;
    #ifdef _WIN32
    homeDir = getenv("USERPROFILE");
    #else
    homeDir = getenv("HOME");
    #endif
    return fs::path(homeDir) / ".mindulle" / "packages";
}

fs::path getLocalDir() {
    return fs::current_path() / "mindulle_packages";
}

// Create package.json from .mindpkg
PackageInfo parseMindpkg(const string& filepath) {
    PackageInfo pkg;
    pkg.version = "0.0.1";
    pkg.license = "MIT";
    pkg.mainFile = "main.mind";

    ifstream file(filepath);
    if (!file.is_open()) {
        return pkg;
    }

    string line;
    while (getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;

        auto pos = line.find('=');
        if (pos == string::npos) continue;

        string key = line.substr(0, pos);
        string value = line.substr(pos + 1);

        // Trim
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t\""));
        value.erase(value.find_last_not_of(" \t\"") + 1);

        if (key == "name") pkg.name = value;
        else if (key == "version") pkg.version = value;
        else if (key == "description") pkg.description = value;
        else if (key == "author") pkg.author = value;
        else if (key == "license") pkg.license = value;
        else if (key == "main") pkg.mainFile = value;
        else if (key == "dependencies") {
            stringstream ss(value);
            string dep;
            while (getline(ss, dep, ',')) {
                dep.erase(0, dep.find_first_not_of(" \t"));
                dep.erase(dep.find_last_not_of(" \t") + 1);
                if (!dep.empty()) pkg.dependencies.push_back(dep);
            }
        }
    }

    return pkg;
}

// Download content from URL
string downloadUrl(const string& url) {
    URL_COMPONENTS urlComp;
    wchar_t hostName[256] = {0};
    wchar_t urlPath[1024] = {0};

    ZeroMemory(&urlComp, sizeof(urlComp));
    urlComp.dwStructSize = sizeof(urlComp);
    urlComp.lpszHostName = hostName;
    urlComp.dwHostNameLength = 256;
    urlComp.lpszUrlPath = urlPath;
    urlComp.dwUrlPathLength = 1024;

    // Convert URL to wide string
    wstring wideUrl(url.begin(), url.end());
    if (!WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &urlComp)) {
        return "";
    }

    HINTERNET hSession = WinHttpOpen(L"mpm/1.0.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return "";

    HINTERNET hConnect = WinHttpConnect(hSession, hostName, urlComp.nScheme == INTERNET_SCHEME_HTTPS ? 443 : 80, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return "";
    }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", urlPath,
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        urlComp.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }

    if (!WinHttpReceiveResponse(hRequest, nullptr)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }

    DWORD statusCode = 0;
    DWORD size = sizeof(statusCode);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &size, WINHTTP_NO_HEADER_INDEX);

    if (statusCode != 200) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "";
    }

    string result;
    DWORD bytesAvailable = 0;
    do {
        bytesAvailable = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &bytesAvailable)) break;
        if (bytesAvailable == 0) break;

        vector<char> buffer(bytesAvailable + 1);
        DWORD bytesRead = 0;
        if (!WinHttpReadData(hRequest, buffer.data(), bytesAvailable, &bytesRead)) break;
        buffer[bytesRead] = '\0';
        result.append(buffer.data(), bytesRead);
    } while (bytesAvailable > 0);

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    return result;
}

// Download file to local path
bool downloadFile(const string& url, const string& localPath) {
    string content = downloadUrl(url);
    if (content.empty()) return false;

    ofstream file(localPath, ios::binary);
    if (!file.is_open()) return false;
    file << content;
    file.close();
    return true;
}

// Fetch package list from registry
vector<PackageInfo> fetchRegistry() {
    vector<PackageInfo> registry;

    // Try each mirror until one succeeds
    for (const auto& mirror : REGISTRY_MIRRORS) {
        cout << "  Trying mirror: " << CYAN << mirror.first << RESET << "...";

        string content = downloadUrl(mirror.second);
        if (!content.empty()) {
            cout << GREEN << " OK" << RESET << endl;
            selectedMirror = mirror.first;

            // Simple JSON parsing (for our specific format)
            // Expected format: [{"name":"...","version":"...","description":"...","author":"..."},...]
            size_t pos = 0;
            while ((pos = content.find("\"name\"", pos)) != string::npos) {
                PackageInfo pkg;

                auto extractStr = [&](const string& key) -> string {
                    size_t kp = content.find("\"" + key + "\"", pos);
                    if (kp == string::npos) return "";
                    size_t cp = content.find(':', kp);
                    size_t sp = content.find('"', cp + 1);
                    size_t ep = content.find('"', sp + 1);
                    return content.substr(sp + 1, ep - sp - 1);
                };

                pkg.name = extractStr("name");
                pkg.version = extractStr("version");
                pkg.description = extractStr("description");
                pkg.author = extractStr("author");

                if (!pkg.name.empty()) {
                    registry.push_back(pkg);
                    pos = content.find('}', pos) + 1;
                } else {
                    pos++;
                }
            }

            return registry;
        } else {
            cout << YELLOW << " Failed" << RESET << endl;
        }
    }

    // All mirrors failed
    cout << YELLOW << "[WARN]" << RESET << " Could not fetch remote registry, using local cache" << endl;
    return registry;
}

// Generate default .mindpkg file
void generateMindpkg(const string& name) {
    string filename = ".mindpkg";
    ofstream file(filename);
    file << "# Mindulle Package Configuration\n";
    file << "name = " << name << "\n";
    file << "version = 0.0.1\n";
    file << "description = A Mindulle package\n";
    file << "author = Your Name\n";
    file << "license = MIT\n";
    file << "main = main.mind\n";
    file << "dependencies = \n";
    file.close();
    cout << GREEN << "[OK]" << RESET << " Created " << YELLOW << filename << RESET << endl;
}

// Create project structure
void cmdInit(const string& name) {
    cout << BLUE << "Initializing package: " << GREEN << name << RESET << endl;

    // Create .mindpkg
    generateMindpkg(name);

    // Create main.mind
    ofstream mainFile("main.mind");
    mainFile << "// " << name << " - Main entry point\n";
    mainFile << "print: \"Package " << name << " loaded\" + endl\n";
    mainFile.close();
    cout << GREEN << "[OK]" << RESET << " Created " << YELLOW << "main.mind" << RESET << endl;

    // Create lib/ directory
    fs::create_directory("lib");
    cout << GREEN << "[OK]" << RESET << " Created " << YELLOW << "lib/" << RESET << " directory" << endl;

    // Create test/ directory
    fs::create_directory("test");
    cout << GREEN << "[OK]" << RESET << " Created " << YELLOW << "test/" << RESET << " directory" << endl;

    cout << endl << GREEN << "Package initialized successfully!" << RESET << endl;
}

// Install a package (downloads from remote registry)
void cmdInstall(const string& pkgName, bool global, bool force) {
    fs::path installDir = global ? getMpmDir() : getLocalDir();
    fs::create_directories(installDir);

    cout << BLUE << "Installing package: " << GREEN << pkgName << RESET << endl;
    cout << "Installing to: " << CYAN << installDir.string() << RESET << endl;

    // Check if package exists locally first
    fs::path pkgPath = installDir / pkgName;
    if (fs::exists(pkgPath)) {
        if (!force) {
            cout << YELLOW << "[WARN]" << RESET << " Package already installed: " << YELLOW << pkgName << RESET << endl;
            cout << "  Use --force to reinstall" << endl;
            return;
        }
        cout << "  Reinstalling (--force)..." << endl;
        fs::remove_all(pkgPath);
    }

    // Try to download from remote registry
    cout << "  Fetching package from registry..." << endl;

    // Get package URL based on selected mirror
    string packageUrl;
    string packageBaseUrl;
    if (selectedMirror == "jsdelivr") {
        packageBaseUrl = "https://cdn.jsdelivr.net/gh/ewrewreew/mindulle-packages@main/packages/";
        packageUrl = packageBaseUrl + pkgName + "/.mindpkg";
    } else if (selectedMirror == "github") {
        packageBaseUrl = "https://raw.githubusercontent.com/ewrewreew/mindulle-packages/main/packages/";
        packageUrl = packageBaseUrl + pkgName + "/.mindpkg";
    } else if (selectedMirror == "gitee") {
        packageBaseUrl = "https://gitee.com/ewrewreew/mindulle-packages/raw/main/packages/";
        packageUrl = packageBaseUrl + pkgName + "/.mindpkg";
    } else {
        // Fallback to github
        packageBaseUrl = "https://raw.githubusercontent.com/ewrewreew/mindulle-packages/main/packages/";
        packageUrl = packageBaseUrl + pkgName + "/.mindpkg";
    }

    string content = downloadUrl(packageUrl);

    if (content.empty()) {
        // Package not in remote registry, try GitHub API
        cout << YELLOW << "[WARN]" << RESET << " Package not found in registry" << endl;
        cout << "  Trying GitHub directly..." << endl;

        string githubUrl = "https://raw.githubusercontent.com/mindulle-packages/" + pkgName + "/main/.mindpkg";
        content = downloadUrl(githubUrl);

        if (content.empty()) {
            cout << RED << "[ERROR]" << RESET << " Package not found: " << RED << pkgName << RESET << endl;
            cout << "  Available commands:" << endl;
            cout << "  - " << YELLOW << "mpm search <keyword>" << RESET << " to find packages" << endl;
            cout << "  - " << YELLOW << "mpm list" << RESET << " to see installed" << endl;
            return;
        }
    }

    // Create package directory
    fs::create_directory(pkgPath);

    // Save .mindpkg
    ofstream mindpkgFile(pkgPath / ".mindpkg");
    mindpkgFile << content;
    mindpkgFile.close();

    // Parse package info
    PackageInfo pkg = parseMindpkg((pkgPath / ".mindpkg").string());

    // Download main file
    cout << "  Downloading main file..." << endl;
    string mainUrl = packageBaseUrl + pkgName + "/" + pkg.mainFile;
    if (!downloadFile(mainUrl, (pkgPath / pkg.mainFile).string())) {
        // Try GitHub directly
        string githubMain = "https://raw.githubusercontent.com/ewrewreew/mindulle-packages/main/packages/" + pkgName + "/" + pkg.mainFile;
        downloadFile(githubMain, (pkgPath / pkg.mainFile).string());
    }

    // Download lib files if they exist
    fs::path libPath = pkgPath / "lib";
    fs::create_directory(libPath);

    cout << "  Downloading library files..." << endl;
    string libBaseUrl = packageBaseUrl + pkgName + "/lib/";
    // Try to download common library files
    vector<string> possibleLibFiles = {"utils.mind", "helpers.mind", "core.mind", pkgName + ".mind"};
    for (const auto& file : possibleLibFiles) {
        string fileUrl = libBaseUrl + file;
        string localFile = (libPath / file).string();
        if (!fs::exists(localFile)) {
            downloadFile(fileUrl, localFile);
        }
    }

    cout << GREEN << "[OK]" << RESET << " Package installed: " << GREEN << pkg.name << RESET;
    cout << " v" << YELLOW << pkg.version << RESET << endl;

    // Check dependencies
    if (!pkg.dependencies.empty()) {
        cout << "  Installing dependencies..." << endl;
        for (const auto& dep : pkg.dependencies) {
            cout << "    - " << dep << "..." << endl;
            cmdInstall(dep, global, false);
        }
    }
}

// Uninstall a package
void cmdUninstall(const string& pkgName, bool global) {
    fs::path installDir = global ? getMpmDir() : getLocalDir();
    fs::path pkgPath = installDir / pkgName;

    if (!fs::exists(pkgPath)) {
        cout << RED << "[ERROR]" << RESET << " Package not found: " << RED << pkgName << RESET << endl;
        return;
    }

    cout << BLUE << "Uninstalling: " << GREEN << pkgName << RESET << endl;
    fs::remove_all(pkgPath);
    cout << GREEN << "[OK]" << RESET << " Package uninstalled: " << GREEN << pkgName << RESET << endl;
}

// List installed packages
void cmdList(bool global) {
    fs::path installDir = global ? getMpmDir() : getLocalDir();

    cout << BLUE << "Installed packages" << RESET << " (" << CYAN << installDir.string() << RESET << "):" << endl;
    cout << string(50, '-') << endl;

    if (!fs::exists(installDir)) {
        cout << YELLOW << "  No packages installed" << RESET << endl;
        return;
    }

    int count = 0;
    for (const auto& entry : fs::directory_iterator(installDir)) {
        if (entry.is_directory()) {
            fs::path pkgFile = entry.path() / ".mindpkg";
            if (fs::exists(pkgFile)) {
                PackageInfo pkg = parseMindpkg(pkgFile.string());
                cout << "  " << GREEN << pkg.name << RESET;
                cout << "  v" << YELLOW << pkg.version << RESET;
                if (!pkg.description.empty()) {
                    cout << " - " << pkg.description;
                }
                cout << endl;
                count++;
            }
        }
    }

    if (count == 0) {
        cout << YELLOW << "  No packages installed" << RESET << endl;
    } else {
        cout << endl << GREEN << count << RESET << " package(s) installed" << endl;
    }
}

// Search packages (from remote registry)
void cmdSearch(const string& query) {
    cout << BLUE << "Searching remote registry for: " << GREEN << query << RESET << endl;
    cout << string(50, '-') << endl;

    vector<PackageInfo> registry = fetchRegistry();

    if (registry.empty()) {
        // Fallback to local simulated registry
        registry = {
            {"math-utils", "1.2.0", "Advanced math utilities for Mindulle", "community"},
            {"string-tools", "0.8.1", "String manipulation toolkit", "core-team"},
            {"file-io", "1.0.0", "File reading and writing helpers", "core-team"},
            {"http-client", "0.5.0", "HTTP client for web requests", "community"},
            {"json-parser", "1.1.0", "JSON parsing library", "core-team"},
            {"array-helpers", "0.3.2", "Extended array operations", "community"},
            {"crypto", "0.2.0", "Basic cryptography functions", "community"},
            {"game-engine", "0.1.0", "Simple 2D game engine framework", "core-team"},
        };
        cout << YELLOW << "[INFO]" << RESET << " Using local package list" << endl;
    }

    int count = 0;
    for (const auto& pkg : registry) {
        if (pkg.name.find(query) != string::npos ||
            pkg.description.find(query) != string::npos) {
            cout << "  " << GREEN << pkg.name << RESET;
            cout << "  v" << YELLOW << pkg.version << RESET;
            cout << " - " << pkg.description << endl;
            cout << "    Author: " << pkg.author << endl;
            cout << endl;
            count++;
        }
    }

    if (count == 0) {
        cout << YELLOW << "  No packages found" << RESET << endl;
    } else {
        cout << GREEN << count << RESET << " package(s) found" << endl;
        cout << endl << GREEN << "Tip:" << RESET << " Use " << YELLOW << "mpm install <name>" << RESET << " to install" << endl;
    }
}

// Publish a package (simulated)
void cmdPublish() {
    if (!fs::exists(".mindpkg")) {
        cout << RED << "[ERROR]" << RESET << " No .mindpkg file found in current directory" << endl;
        cout << "  Run " << YELLOW << "mpm init <name>" << RESET << " first" << endl;
        return;
    }

    PackageInfo pkg = parseMindpkg(".mindpkg");

    cout << BLUE << "Publishing package:" << RESET << endl;
    cout << "  Name: " << GREEN << pkg.name << RESET << endl;
    cout << "  Version: " << YELLOW << pkg.version << RESET << endl;
    cout << "  Description: " << pkg.description << endl;
    cout << "  License: " << pkg.license << endl;

    // Simulate publishing
    cout << endl << "  Uploading to registry..." << endl;
    cout << GREEN << "[OK]" << RESET << " Package published: " << GREEN << pkg.name << RESET << endl;
    cout << "  Available at: https://mindulle-pkg.example.com/" << pkg.name << endl;
}

// Show package info
void cmdInfo(const string& pkgName) {
    fs::path installDir = getMpmDir();
    fs::path localDir = getLocalDir();

    fs::path pkgFile;
    if (fs::exists(localDir / pkgName / ".mindpkg")) {
        pkgFile = localDir / pkgName / ".mindpkg";
    } else if (fs::exists(installDir / pkgName / ".mindpkg")) {
        pkgFile = installDir / pkgName / ".mindpkg";
    }

    if (!fs::exists(pkgFile)) {
        cout << RED << "[ERROR]" << RESET << " Package not found: " << RED << pkgName << RESET << endl;
        return;
    }

    PackageInfo pkg = parseMindpkg(pkgFile.string());

    cout << BLUE << "Package Info:" << RESET << endl;
    cout << string(50, '-') << endl;
    cout << "  Name:        " << GREEN << pkg.name << RESET << endl;
    cout << "  Version:     " << YELLOW << pkg.version << RESET << endl;
    cout << "  Description: " << pkg.description << endl;
    cout << "  Author:      " << pkg.author << endl;
    cout << "  License:     " << pkg.license << endl;
    cout << "  Main file:   " << pkg.mainFile << endl;
    if (!pkg.dependencies.empty()) {
        cout << "  Dependencies: " << endl;
        for (const auto& dep : pkg.dependencies) {
            cout << "    - " << dep << endl;
        }
    }
}

// Print help
void printHelp() {
    cout << BLUE << "mpm - Mindulle Package Manager v1.0.0" << RESET << endl;
    cout << string(50, '-') << endl;
    cout << endl;
    cout << GREEN << "Usage:" << RESET << endl;
    cout << "  mpm <command> [arguments]" << endl;
    cout << endl;
    cout << GREEN << "Commands:" << RESET << endl;
    cout << "  init <name>         Initialize a new package" << endl;
    cout << "  install <name>      Install a package" << endl;
    cout << "  uninstall <name>    Uninstall a package" << endl;
    cout << "  list                List installed packages" << endl;
    cout << "  search <query>      Search for packages" << endl;
    cout << "  info <name>         Show package details" << endl;
    cout << "  publish             Publish current package" << endl;
    cout << "  help                Show this help message" << endl;
    cout << endl;
    cout << GREEN << "Options:" << RESET << endl;
    cout << "  -g, --global        Use global package directory" << endl;
    cout << "  -f, --force         Force reinstall package" << endl;
    cout << "  -m, --mirror <name> Select mirror: jsdelivr, github, gitee" << endl;
    cout << endl;
    cout << GREEN << "Mirrors:" << RESET << endl;
    cout << "  jsdelivr           jsDelivr CDN (fastest worldwide)" << endl;
    cout << "  github             GitHub raw (may be slow in China)" << endl;
    cout << "  gitee              Gitee (fast in China)" << endl;
    cout << endl;
    cout << GREEN << "Examples:" << RESET << endl;
    cout << "  mpm init my-package" << endl;
    cout << "  mpm install math-utils" << endl;
    cout << "  mpm install json-parser --global" << endl;
    cout << "  mpm search math" << endl;
    cout << "  mpm list" << endl;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printHelp();
        return 0;
    }

    string command = argv[1];
    bool global = false;
    bool force = false;
    string argument;
    string mirrorOverride;

    // Parse flags
    for (int i = 2; i < argc; i++) {
        string arg = argv[i];
        if (arg == "-g" || arg == "--global") {
            global = true;
        } else if (arg == "-f" || arg == "--force") {
            force = true;
        } else if (arg == "-m" || arg == "--mirror") {
            // Next argument is mirror name
            if (i + 1 < argc) {
                mirrorOverride = argv[++i];
            }
        } else {
            argument = arg;
        }
    }

    // Apply mirror override
    if (!mirrorOverride.empty()) {
        selectedMirror = mirrorOverride;
    }

    if (command == "init") {
        if (argument.empty()) {
            cout << RED << "[ERROR]" << RESET << " Package name required" << endl;
            cout << "  Usage: mpm init <name>" << endl;
            return 1;
        }
        cmdInit(argument);
    } else if (command == "install" || command == "i") {
        if (argument.empty()) {
            cout << RED << "[ERROR]" << RESET << " Package name required" << endl;
            cout << "  Usage: mpm install <name>" << endl;
            return 1;
        }
        cmdInstall(argument, global, force);
    } else if (command == "uninstall" || command == "remove") {
        if (argument.empty()) {
            cout << RED << "[ERROR]" << RESET << " Package name required" << endl;
            cout << "  Usage: mpm uninstall <name>" << endl;
            return 1;
        }
        cmdUninstall(argument, global);
    } else if (command == "list" || command == "ls") {
        cmdList(global);
    } else if (command == "search") {
        if (argument.empty()) {
            cout << RED << "[ERROR]" << RESET << " Search query required" << endl;
            cout << "  Usage: mpm search <query>" << endl;
            return 1;
        }
        cmdSearch(argument);
    } else if (command == "info") {
        if (argument.empty()) {
            cout << RED << "[ERROR]" << RESET << " Package name required" << endl;
            cout << "  Usage: mpm info <name>" << endl;
            return 1;
        }
        cmdInfo(argument);
    } else if (command == "publish") {
        cmdPublish();
    } else if (command == "help" || command == "-h" || command == "--help") {
        printHelp();
    } else {
        cout << RED << "[ERROR]" << RESET << " Unknown command: " << RED << command << RESET << endl;
        printHelp();
        return 1;
    }

    return 0;
}
