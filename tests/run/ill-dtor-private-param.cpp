// expect: ill-formed
// [expr.call]/7, [class.dtor]/14: a parameter is initialized and destroyed in the context of the
// calling function; g copies x into the parameter of f and cannot name its private destructor. The
// definition of f alone invokes no destructor of its parameter.
class X {
  ~X() {}
public:
  X() {}
  X(const X&) {}
};
int f(X) { return 1; }
int g(X& x) { return f(x); }
int main() { return 0; }
