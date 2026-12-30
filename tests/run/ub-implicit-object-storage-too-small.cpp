// expect: undefined
// [intro.object]/13, /14 (S68): an access through an int* to storage operator new returned for two bytes: implicit object creation
// creates objects "in its specified region of storage", in which no int fits
int main() { int* q = static_cast<int*>(operator new(2)); *q = 1; int r = *q; operator delete(q); return r - 1; }
