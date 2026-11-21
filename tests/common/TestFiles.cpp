#include "TestFiles.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;

std::string FreshDir(const std::string& name) {
  const fs::path dir = fs::path(ET_WORK_DIR) / name;
  fs::remove_all(dir);
  fs::create_directories(dir);
  return dir.string();
}

std::string WriteText(const std::string& path, const std::string& text) {
  fs::create_directories(fs::path(path).parent_path());
  std::ofstream out(path, std::ios::trunc);
  if (!out) throw std::runtime_error("cannot write " + path);
  out << text;
  return path;
}

std::string WriteYaml(const std::string& name, const std::string& text) {
  return WriteText((fs::path(ET_WORK_DIR) / "yaml" / (name + ".yaml")).string(), text);
}

std::string WriteFileList(const std::string& path, const std::vector<std::string>& files) {
  std::string text;
  for (const auto& f : files) text += f + "\n";
  return WriteText(path, text);
}
