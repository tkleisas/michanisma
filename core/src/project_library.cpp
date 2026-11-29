// Project library: a directory of named JSON projects, the active project,
// and the last-project marker. Filesystem only; no Android or JUCE.

#include "mich/engine.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace mich {
namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

std::string trim(std::string s) {
    const auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

std::string displayName(const std::string& raw) {
    std::string name = trim(raw);
    if (name.empty()) name = "PROJECT";
    if (name.size() > 28) name.resize(28);
    return name;
}

std::string slug(const std::string& name) {
    std::string out;
    for (unsigned char c : name) {
        if (std::isalnum(c)) {
            out.push_back(char(std::tolower(c)));
        } else if (c == ' ' || c == '-' || c == '_') {
            if (!out.empty() && out.back() != '-') out.push_back('-');
        }
        if (out.size() >= 36) break;
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out.empty() ? "project" : out;
}

std::string lastProjectFile(const std::string& dir) {
    return (fs::path(dir) / ".last").string();
}

std::string projectDisplayName(const fs::path& path) {
    try {
        std::ifstream f(path, std::ios::binary);
        if (!f) return path.stem().string();
        json j;
        f >> j;
        if (j.is_object()) {
            const std::string n = j.value("name", std::string());
            if (!n.empty()) return n;
        }
    } catch (...) {
    }
    return path.stem().string();
}

std::string uniqueName(const std::string& wanted,
                       const std::vector<std::string>& used) {
    std::string base = displayName(wanted);
    std::string name = base;
    for (int n = 2; n < 1000; ++n) {
        bool clash = false;
        for (const auto& u : used)
            if (u == name) { clash = true; break; }
        if (!clash) return name;
        name = base + " " + std::to_string(n);
    }
    return base;
}

}  // namespace

void Engine::setProjectDirectory(const std::string& dir) {
    m_projectDir = dir;
    if (!m_projectDir.empty()) {
        std::error_code ec;
        fs::create_directories(m_projectDir, ec);
    }
    refreshProjects();
}

const std::string& Engine::projectDirectory() const {
    return m_projectDir;
}

void Engine::refreshProjects() {
    m_projectEntries.clear();
    if (m_projectDir.empty()) return;

    std::error_code ec;
    fs::directory_iterator it(m_projectDir, ec);
    if (ec) return;
    for (const auto& entry : it) {
        if (!entry.is_regular_file(ec)) continue;
        const fs::path path = entry.path();
        if (path.extension() != ".json") continue;
        m_projectEntries.push_back(
            {projectDisplayName(path), path.string()});
    }
    std::sort(m_projectEntries.begin(), m_projectEntries.end(),
              [](const ProjectEntry& a, const ProjectEntry& b) {
                  std::string la = a.name, lb = b.name;
                  std::transform(la.begin(), la.end(), la.begin(),
                                 [](unsigned char c) {
                                     return char(std::tolower(c));
                                 });
                  std::transform(lb.begin(), lb.end(), lb.begin(),
                                 [](unsigned char c) {
                                     return char(std::tolower(c));
                                 });
                  if (la != lb) return la < lb;
                  return a.path < b.path;
              });
    m_projectIndex = -1;
    for (int i = 0; i < int(m_projectEntries.size()); ++i) {
        if (m_projectEntries[size_t(i)].path == m_projectPath) {
            m_projectIndex = i;
            break;
        }
    }
    if (m_projectIndex >= 0)
        m_projectPage = m_projectIndex / 4;
    else if (m_projectPage * 4 >= int(m_projectEntries.size()))
        m_projectPage = 0;
}

bool Engine::openLastProject(std::string& error) {
    refreshProjects();
    std::string wanted;
    if (!m_projectDir.empty()) {
        std::ifstream f(lastProjectFile(m_projectDir), std::ios::binary);
        if (f) std::getline(f, wanted);
    }
    std::string path;
    if (!wanted.empty()) {
        const fs::path candidate = fs::path(m_projectDir) /
                                   fs::path(wanted).filename();
        if (fs::exists(candidate)) path = candidate.string();
    }
    if (path.empty() && !m_projectEntries.empty())
        path = m_projectEntries.front().path;
    if (path.empty()) {
        newProject();
        return saveProjectCurrent(error);
    }
    return loadProject(path, error);
}

int Engine::projectCount() const {
    return int(m_projectEntries.size());
}

const std::string& Engine::projectNameAt(int index) const {
    static const std::string empty;
    if (index < 0 || index >= int(m_projectEntries.size())) return empty;
    return m_projectEntries[size_t(index)].name;
}

int Engine::projectIndex() const {
    return m_projectIndex;
}

int Engine::projectPage() const {
    return m_projectPage;
}

void Engine::setProjectPage(int page) {
    const int pages = std::max(1, (projectCount() + 3) / 4);
    m_projectPage = std::clamp(page, 0, pages - 1);
}

bool Engine::loadProjectAt(int index, std::string& error) {
    if (index < 0 || index >= int(m_projectEntries.size())) {
        error = "no such project";
        return false;
    }
    const std::string target = m_projectEntries[size_t(index)].path;
    if (!m_projectPath.empty() && target != m_projectPath) {
        if (!saveProjectCurrent(error)) return false;
    }
    return loadProject(target, error);
}

bool Engine::saveProjectCurrent(std::string& error) {
    if (m_projectDir.empty()) {
        error = "no project directory";
        return false;
    }
    if (m_projectPath.empty()) {
        const std::string base = slug(m_projectName);
        fs::path path = fs::path(m_projectDir) / (base + ".json");
        for (int n = 2; fs::exists(path); ++n)
            path = fs::path(m_projectDir) /
                   (base + "-" + std::to_string(n) + ".json");
        m_projectPath = path.string();
    }
    return saveProject(m_projectPath, error);
}

bool Engine::newProjectNamed(const std::string& name, std::string& error) {
    if (m_projectDir.empty()) {
        error = "no project directory";
        return false;
    }
    if (!m_projectPath.empty()) {
        std::string saveError;
        if (!saveProjectCurrent(saveError)) {
            error = saveError;
            return false;
        }
    }
    std::vector<std::string> used;
    for (const auto& e : m_projectEntries) used.push_back(e.name);
    const std::string unique = uniqueName(name, used);

    newProject();
    m_projectName = unique;
    m_projectPath.clear();
    if (!saveProjectCurrent(error)) return false;
    return true;
}

bool Engine::renameProject(const std::string& name, std::string& error) {
    const std::string wanted = trim(name);
    if (wanted.empty()) {
        error = "empty project name";
        return false;
    }
    std::vector<std::string> used;
    for (int i = 0; i < projectCount(); ++i)
        if (i != m_projectIndex) used.push_back(projectNameAt(i));
    m_projectName = uniqueName(wanted, used);
    if (m_projectPath.empty()) return saveProjectCurrent(error);
    return saveProject(m_projectPath, error);
}

bool Engine::deleteCurrentProject(std::string& error) {
    if (m_projectPath.empty()) {
        error = "no active project";
        return false;
    }
    std::error_code ec;
    fs::remove(m_projectPath, ec);
    if (ec) {
        error = "cannot delete project";
        return false;
    }
    m_projectPath.clear();
    refreshProjects();
    if (m_projectEntries.empty()) {
        newProject();
        return saveProjectCurrent(error);
    }
    return loadProjectAt(0, error);
}

const std::string& Engine::currentProjectPath() const {
    return m_projectPath;
}

void Engine::rememberProject(const std::string& path) {
    m_projectPath = path;
    if (m_projectDir.empty()) return;
    std::ofstream f(lastProjectFile(m_projectDir), std::ios::binary);
    if (f) f << fs::path(path).filename().string() << '\n';
    refreshProjects();
}

void Engine::requestUiAction(int action) {
    m_uiAction.store(action, std::memory_order_relaxed);
}

int Engine::takeUiAction() {
    return m_uiAction.exchange(0, std::memory_order_relaxed);
}

}  // namespace mich
