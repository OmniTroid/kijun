// expect: ill-formed
// [class.base.init]/8: a mem-initializer binds a reference member to a temporary expression, a static_cast's result
struct T { const int& r; T() : r(static_cast<const int&>(1)) {} };
int main() { T t; return 0; }
