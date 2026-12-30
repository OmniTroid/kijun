// expect: undefined
// [basic.life]/8, [basic.indet]/2, [intro.object]/13 (S68): a read of a member of a union implicitly created in storage operator new
// returned, before any assignment: undefined under both readings of whether implicit object creation can create the union with an
// active member (none active, or the member's value indeterminate; docs/UNCLEAR.md)
union U { int i; float f; };
int main() { U* u = static_cast<U*>(operator new(sizeof(U))); int r = u->i; operator delete(u); return r; }
