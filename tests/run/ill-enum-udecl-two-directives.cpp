// expect: ill-formed
// [basic.lookup.general]/1: two namespaces whose using-enum-declarations name enumerators of two enumerations
// of one name, both nominated: the declarations found do not denote one entity
enum class E { x = 3 };
enum class F { x = 4 };
namespace A { using enum E; }
namespace B { using enum F; }
using namespace A;
using namespace B;
int main() { return (int)x; }
