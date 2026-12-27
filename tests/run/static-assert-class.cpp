// expect: exit 7
// [class.mem.general]/1, /8: a static_assert-declaration is a member-declaration; in a class being defined it is
// not a complete-class context, so it sees the members declared before it
struct T {
  static const int a = 1;
  static_assert(a == 1, "a member before it");
  int x;
  static const int b = a + 1;
  static_assert(b == 2);
  struct In {
    static const int c = 3;
    static_assert(c + b == 5);
  };
  static_assert(In::c == 3);
  enum { k = 4 };
  static_assert(k == 4);
};
static_assert(T::a + T::b == 3);
int main() {
  struct L {
    static_assert(sizeof(int) >= 2, "in a local class");
    int z;
  };
  L l{7};
  return l.z;
}
