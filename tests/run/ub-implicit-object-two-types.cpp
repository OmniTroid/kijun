// expect: undefined
// [intro.object]/9, /13, [basic.lval]/11 (S68): [ub:intro.object.implicit.create]'s example: an int and then a float written at
// the start of storage operator new returned; no set of implicitly created objects has both an int and a float within their
// lifetimes at one address (neither is nested within the other)
int main() { void* p = operator new(8); *static_cast<int*>(p) = 0; *static_cast<float*>(p) = 0.0f; operator delete(p); return 0; }
