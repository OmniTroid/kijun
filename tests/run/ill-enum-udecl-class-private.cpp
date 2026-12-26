// expect: ill-formed
// [namespace.udecl]/16, [class.access.general]/4: access control is applied to the using-declarator: a private
// one cannot be named outside the class
enum class fruit { orange = 1 };
class S { using enum fruit; };
int main() { return (int)S::orange; }
