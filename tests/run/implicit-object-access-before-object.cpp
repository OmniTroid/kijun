// expect: exit 0
// [intro.object]/13, /14, /16 (S68): an access through a pointer into storage operator new returned before any new-expression
// created an object there: implicit object creation creates an int there (/15's make_x), which the machine chooses at the
// access (MODEL.md 9.1's S68 [D]: the maximal array of int that fits, int[1])
int main() { int* q = static_cast<int*>(operator new(4)); *q = 1; int r = *q; operator delete(q); return r - 1; }
