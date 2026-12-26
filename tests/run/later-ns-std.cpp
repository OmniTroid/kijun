// expect: not in the reference yet
// [namespace.std]/1: namespace std is the library's, which the subset does not have; a program that
// adds to it has undefined behaviour
namespace std { int x = 0; }
int main() { return 0; }
