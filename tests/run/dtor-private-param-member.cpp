// expect: exit 1
// [expr.call]/7, [class.dtor]/14: the parameter of f is destroyed in the context of the calling
// function, here a member function of X, which can name the private destructor.
class X {
  ~X() {}
public:
  X() {}
  static int call();
};
int f(X) { return 1; }
int X::call() { return f(X()); }
int main() { return X::call(); }
