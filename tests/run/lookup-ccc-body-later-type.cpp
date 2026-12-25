// expect: exit 24
// [class.mem.general]/7, [class.member.lookup]/3: a member function body is a complete-class
// context, so a member type declared after it is found there
struct C {
  int f() { T x = 3; return x * sizeof(T); }
  typedef long T;
};
int main() { C c; return c.f(); }
