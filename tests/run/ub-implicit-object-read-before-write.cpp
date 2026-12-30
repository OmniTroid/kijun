// expect: undefined
// [basic.indet]/1, /2, [intro.object]/13 (S68): a read before any write of an int implicitly created in storage operator new
// returned: whatever objects implicit object creation created, they have dynamic storage duration, so their bytes have
// indeterminate values, whose reading as an int is undefined
int main() { int* q = static_cast<int*>(operator new(8)); int r = *q; operator delete(q); return r; }
