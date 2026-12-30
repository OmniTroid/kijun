// expect: not in the reference yet
// [intro.object]/13, /14, /16 (S67): an access through a pointer into storage operator new returned before any new-expression
// created an object there: defined if implicit object creation created an int ([intro.object]/15's make_x), which the machine
// does not choose (MODEL.md 9.4)
int main() { int* q = static_cast<int*>(operator new(4)); *q = 1; int r = *q; operator delete(q); return r - 1; }
