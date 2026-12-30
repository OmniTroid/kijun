// expect: ill-formed
// [expr.new]/8.1 (S65): a bound that is a potentially evaluated core constant expression with an invalid value makes the
// program ill-formed whatever the allocation function: the nothrow form's null result (/8.2.1) is only for other bounds
#include <new>
int main() { int* p = new (std::nothrow) int[-1]; return p == nullptr; }
