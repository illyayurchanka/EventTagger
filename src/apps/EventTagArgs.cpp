#include "EventTagArgs.hpp"

#include <iostream>

Args::Args(int argc, char** argv, int first, const std::string& flags) {
  for (int i = first; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "-h" || a == "--help") {
      help_ = true;
    } else if (a.size() != 2 || a[0] != '-') {
      if (a.size() > 1 && a[0] == '-') throw UsageError("unknown option " + a);
      positional_.push_back(a);
    } else if (flags.find(a[1]) == std::string::npos) {
      throw UsageError("unknown option " + a);
    } else if (i + 1 >= argc) {
      throw UsageError("missing value for " + a);
    } else if (!values_.emplace(a[1], argv[++i]).second) {
      throw UsageError(a + " given twice");
    }
  }
}

std::string Args::Get(char flag) const {
  const auto it = values_.find(flag);
  return it == values_.end() ? "" : it->second;
}

std::string Args::Need(char flag) const {
  const std::string v = Get(flag);
  if (v.empty()) throw UsageError(std::string("missing -") + flag);
  return v;
}

void Args::NoPositional() const {
  if (!positional_.empty()) throw UsageError("unexpected argument " + positional_.front());
}

std::string Either(const std::string& option, const std::string& config, const std::string& what) {
  if (!option.empty()) return option;
  if (config.empty()) throw UsageError("no " + what);
  return config;
}

double ParseNumber(const std::string& text, const std::string& what) {
  std::size_t used = 0;
  double v = 0;
  try {
    v = std::stod(text, &used);
  } catch (const std::exception&) {
    used = 0;
  }
  if (used == 0 || used != text.size()) throw UsageError(what + " '" + text + "' is not a number");
  return v;
}

int RunApp(const std::string& name, const std::string& usage, const std::function<int()>& body) {
  try {
    return body();
  } catch (const UsageError& e) {
    std::cerr << name << ": " << e.what() << "\n" << usage;
  } catch (const std::exception& e) {
    std::cerr << name << ": " << e.what() << "\n";
  }
  return 1;
}
