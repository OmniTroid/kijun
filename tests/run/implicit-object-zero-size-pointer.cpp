// expect: exit 0
// [basic.stc.dynamic.allocation]/2, [intro.object]/16, [expr.static.cast]/12 (S68): the pointer a request for zero size returned,
// converted to int* and compared: no indirection, which would be undefined (ub-implicit-object-zero-size-indirection.cpp)
int main() { void* p = operator new(0); int* q = static_cast<int*>(p); bool b = q != nullptr && q == static_cast<int*>(p); operator delete(p); return b ? 0 : 1; }
