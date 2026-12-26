// expect: exit 0
// [basic.lookup.unqual]/1: active using-directives through a cycle of directives (A nominates B, B
// nominates A): each namespace is considered once, and the lookup ends
namespace A { int a = 1; }
namespace B { using namespace A; int b = 2; }
namespace A { using namespace B; }
using namespace A;
int main() { return a + b == 3 ? 0 : 1; }
