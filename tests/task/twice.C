#include "../../macro/run_evtag.C"

int twice(const std::string& dir) {
  const int a = run_evtag(dir + "/x.yaml", dir + "/a.txt", dir + "/out_twice_a");
  const int b = run_evtag(dir + "/x.yaml", dir + "/b.txt", dir + "/out_twice_b");
  std::cout << "twice: rc " << a << " " << b << ", tasks left " << AnalysisTree::TaskManager::GetInstance()->Tasks().size() << "\n";
  return a + b;
}
