// expect: undefined
// [basic.life]/7 (S69): after a placement new-expression of an int reused the storage of a long, the pointer to the long, whose
// lifetime has ended, as the operand of a delete-expression
#include <new>
int main() { long* p = new long(1); new (p) int(2); delete p; return 0; }
