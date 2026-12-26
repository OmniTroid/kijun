// expect: not in the reference yet
// [namespace.unnamed]/1: an attribute-specifier-seq on an unnamed-namespace-definition
namespace [[maybe_unused]] { int x = 0; }
int main() { return x; }
