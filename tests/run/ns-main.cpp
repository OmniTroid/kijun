// expect: exit 5
// [basic.start.main]/3: main is the function of the global scope; the name is not otherwise
// reserved, so N::main is an ordinary function
namespace N { int main() { return 5; } }
int main() { return N::main(); }
