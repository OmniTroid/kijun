// expect: not in the reference yet
// [namespace.def.general]/5: an attribute-specifier-seq on a namespace-definition
namespace [[maybe_unused]] N { int x = 2; }
int main() { return N::x - 2; }
