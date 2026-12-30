// expect: not in the reference yet
// [basic.stc.dynamic.allocation]/2, [intro.object]/16 (S67): a conversion of the pointer a request for zero size returned, whose
// indirection is undefined ("the effect of indirecting through a pointer returned from a request for zero size"); the conversion
// stops first
int main() { void* p = operator new(0); int* q = static_cast<int*>(p); bool b = q != nullptr; operator delete(p); return b ? 0 : 1; }
