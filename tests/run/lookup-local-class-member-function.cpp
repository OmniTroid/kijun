// expect: exit 8
// [class.local], [class.mem.general]/7: a member function body of a local class is a complete-class
// context; it finds the class's member type declared after it and the enclosing block's typedef.
int main() {
  typedef int U;
  struct L {
    int g() { U u = 3; T t = 5; return t + u; }
    typedef int T;
  };
  L l;
  return l.g();
}
