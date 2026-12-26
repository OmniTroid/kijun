// expect: exit 0
// [namespace.udecl]/16, [class.access.general]/4: the using-declarators of a private using-enum-declaration are
// private: usable in the class
enum class fruit { orange = 1 };
class S { using enum fruit; public: int f() { return (int)orange; } };
int main() { S s; return s.f() == 1 ? 0 : 1; }
