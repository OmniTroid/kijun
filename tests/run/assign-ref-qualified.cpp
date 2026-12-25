// expect: exit 21
// [over.match.funcs.general]/4: the implicit object parameter of an assignment operator with the
// ref-qualifier `&` is an lvalue reference, with `&&` an rvalue reference; `x = 5` selects the first,
// `X() = 5` the second ([over.match.oper]/2, [over.assign]).
struct X {
  int k = 0;
  int operator=(int) & { return 1; }
  int operator=(int) &&;
};
int X::operator=(int) && { return 20; }
int main() { X x; return (x = 5) + (X() = 5); }
