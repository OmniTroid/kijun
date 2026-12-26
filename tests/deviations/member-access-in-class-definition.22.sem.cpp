// expect: exit 2
// [class.static.general]/1, [over.match.funcs.general]/4: `d.g()` in the definition of D calls the
// static member function of its base class B for the object expression `d`, which is evaluated; a
// static member function's implicit object parameter matches any object, so D need not convert to B
struct B { static int g() { return 2; } };
struct D : B { static D d; static inline int y = d.g(); };
D D::d;
int main() { return D::y; }
