// expect: exit 0
// [enum.udecl]/1: `::E` designates the enumeration of the global namespace ([expr.prim.id.qual]/4), not the
// one of the enclosing namespace
enum class E { a = 7 };
namespace N { enum class E { a = 1 }; int g() { using enum ::E; return (int)a; } }
int main() { return N::g() == 7 ? 0 : 1; }
