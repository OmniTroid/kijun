// expect: exit 0
// [using.headers]/1: the implementation's <typeinfo> makes std::type_info, std::bad_cast and
// std::bad_typeid available ([typeinfo.syn]); [bad.cast]'s synopsis names std::exception as their base
#include <typeinfo>
int main() {
  std::bad_cast c;
  std::bad_typeid t;
  std::exception& e = c;
  const std::type_info* p = nullptr;
  return (&e == &c && p == nullptr) ? 0 : 1;
}
