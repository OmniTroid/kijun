// expect: ill-formed
// [namespace.udecl]/16, [class.access.base]/5: a protected using-enum-declaration's enumerators named outside
// the classes
enum class fruit { orange = 1 };
class S { protected: using enum fruit; };
struct D : S { };
int main() { return (int)D::orange; }
