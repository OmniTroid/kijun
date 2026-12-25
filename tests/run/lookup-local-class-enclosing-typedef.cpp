// expect: exit 9
// [class.local]/1, [basic.lookup.unqual]: a local class's member function finds a typedef-name of the
// enclosing block
int main() {
  typedef int T;
  struct L { T f() { T t = 9; return t; } };
  L l;
  return l.f();
}
