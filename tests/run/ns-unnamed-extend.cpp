// expect: exit 0
// [namespace.unnamed]/1: every unnamed-namespace-definition of one scope names the same namespace,
// unique to the translation unit: the second extends the first, so a is found in it
namespace { int a = 1; }
namespace { int b = a + 1; }
int main() { return a + b == 3 ? 0 : 1; }
