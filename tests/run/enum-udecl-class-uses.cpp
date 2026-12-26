// expect: exit 0
// [enum.udecl]/3: the enumerators in a default member initializer, a mem-initializer and a member function body
// ([class.mem.general]/10: complete-class contexts), unqualified ([class.member.lookup])
enum class fruit { orange = 1, apple = 2 };
struct S {
  using enum fruit;
  fruit f = apple;
  fruit g;
  S() : g(orange) {}
  int h() { return (int)orange + (int)f + (int)g; }
};
int main() { S s; return s.h() == 4 ? 0 : 1; }
