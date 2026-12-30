// expect: not in the reference yet
// [replacement.functions], [new.delete.single]/4 (S63): a program's replacement of operator new(std::size_t)
#include <new>
void* operator new(std::size_t) { static int s[4]; return s; }
int main() { return 0; }
