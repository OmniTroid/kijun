// expect: exit 0
// [enum.udecl]/2 with [basic.lookup.unqual]/2: a using-directive nominating the namespace makes its
// using-declarators visible to unqualified lookup
enum class E { a = 5 };
namespace N { using enum E; }
using namespace N;
int main() { return (int)a == 5 ? 0 : 1; }
