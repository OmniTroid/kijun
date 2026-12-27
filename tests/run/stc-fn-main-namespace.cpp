// expect: exit 2
// [basic.start.main]/3: main in a named namespace is not the main function
namespace N { static int main() { return 2; } }
int main() { return N::main(); }
