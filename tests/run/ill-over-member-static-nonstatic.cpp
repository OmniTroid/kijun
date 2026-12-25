// expect: ill-formed
// [basic.scope.scope]/4: a static and a non-static member function with the same parameter-type-list
// correspond; the class declares the member twice ([class.mem.general]/8).
struct X {
  static int f(int);
  int f(int) const;
};
int main() { return 0; }
