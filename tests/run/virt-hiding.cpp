// expect: exit 55
// [class.virtual]/2 (footnote), /3: a function of the same name that does not correspond (other
// parameters, other cv-qualification) hides the virtual function and does not override it; a function
// of a class further down that corresponds overrides it though it is not visible there
struct B { virtual int f() { return 1; } virtual int g() const { return 10; } };
struct D : B { int f(int) { return 2; } int g() { return 20; } };
struct E : D { int f() { return 3; } int g() const { return 30; } };
int main() { E e; B& b = e; D& d = e; return b.f() + b.g() + d.f(5) + d.g(); }
