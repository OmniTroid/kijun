// expect: not in the reference yet
// [namespace.udir]/2: an attribute-specifier-seq on a using-directive, which appertains to it
namespace N { int x = 0; }
[[maybe_unused]] using namespace N;
int main() { return x; }
