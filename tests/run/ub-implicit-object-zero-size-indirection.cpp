// expect: undefined
// [basic.stc.dynamic.allocation]/2 (S68): "the effect of indirecting through a pointer returned from a request for zero size is
// undefined"
int main() { void* p = operator new(0); int* q = static_cast<int*>(p); int r = *q; operator delete(p); return r; }
