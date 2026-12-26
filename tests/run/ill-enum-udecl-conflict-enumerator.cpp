// expect: ill-formed
// [namespace.udecl]/10: an unscoped enumerator of the scope ([dcl.enum]/12: its name bound there) and the
// enumerator of another enumeration named
enum class E { a };
enum G { a };
using enum E;
int main() {}
