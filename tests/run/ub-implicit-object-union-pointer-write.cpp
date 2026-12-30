// expect: undefined
// [intro.object]/13, [basic.life]/2, [class.union.general]/5 (S69, docs/UNCLEAR.md: decided; before, not in the reference yet): a
// write through a pointer to a member of a union implicitly created in storage operator new returned, before any assignment made a
// member active: implicit object creation begins the lifetime of no union member ([basic.life]/2 lists the ways one begins, and
// implicit object creation is not among them), so no member is active and the write accesses an object outside its lifetime
union U { int i; float f; };
int main() { U* u = static_cast<U*>(operator new(sizeof(U))); int* pi = &u->i; *pi = 3; int r = u->i; operator delete(u); return r - 3; }
