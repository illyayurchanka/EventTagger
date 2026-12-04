#ifndef EVENTTAGGER_EVENTTAGARGS_HPP
#define EVENTTAGGER_EVENTTAGARGS_HPP

#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

struct UsageError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

class Args {
 public:
  Args(int argc, char** argv, int first, const std::string& flags);

  bool Help() const { return help_; }
  std::string Get(char flag) const;
  std::string Need(char flag) const;
  const std::vector<std::string>& Positional() const { return positional_; }
  void NoPositional() const;

 private:
  bool help_{false};
  std::map<char, std::string> values_;
  std::vector<std::string> positional_;
};

std::string Either(const std::string& option, const std::string& config, const std::string& what);
double ParseNumber(const std::string& text, const std::string& what);

int RunApp(const std::string& name, const std::string& usage, const std::function<int()>& body);

#endif
