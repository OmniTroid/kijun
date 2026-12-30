// expect: ill-formed
// [new.syn] (S65): std::nothrow_t's default constructor is explicit, so copy-list-initialization from {} selecting it is
// ill-formed ([over.match.list]/1, [dcl.init.list]/3.5)
#include <new>
std::nothrow_t x = {};
int main() { return 0; }
