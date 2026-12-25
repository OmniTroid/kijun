// expect: exit 10
// [class.member.lookup]/3, [basic.lookup.unqual]/2: in a member function body a data member declared
// later hides a typedef-name of the enclosing scope
typedef int T;
struct C {
  int f() { return T * 2; }
  int T = 5;
};
int main() { C c; return c.f(); }
