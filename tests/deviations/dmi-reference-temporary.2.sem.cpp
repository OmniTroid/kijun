// expect: ill-formed
// [class.base.init]/13: a default member initializer binds a reference member to a temporary expression, a static_cast's
// result designating the temporary it binds ([class.temporary]/6), and default-initialization uses it
struct T { const int& r = static_cast<const int&>(1); };
int main() { T t; return 0; }
