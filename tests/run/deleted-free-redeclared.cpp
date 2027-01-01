// expect: exit 0
// [dcl.fct.def.delete]/4: a deleted definition is the first declaration of the function; later declarations that are not
// definitions redeclare it, also as inline (a deleted function is implicitly inline), and a default argument on it is fine
// (S86)
void f() = delete;
void f();
inline void g(int = 1) = delete;
void g(int);
constexpr int h(int) = delete;
int main() { return 0; }
