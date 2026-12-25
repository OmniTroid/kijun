// expect: exit 7
// [class.mem.general]/7: a default member initializer is a complete-class context, so a member type
// and an enumerator declared after it are found there
struct C {
  int x = sizeof(T) + k;
  typedef short T;
  enum { k = 5 };
};
int main() { C c; return c.x; }
