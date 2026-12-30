// expect: not in the reference yet
// [intro.object]/13, [basic.life]/2, [class.union.general]/5 (S68, docs/UNCLEAR.md): a write through a pointer to a member of a union
// implicitly created in storage operator new returned, before any assignment made a member active: defined if implicit object
// creation can create the union with that member active, undefined if a union member's lifetime begins only as [basic.life]/2
// lists
union U { int i; float f; };
int main() { U* u = static_cast<U*>(operator new(sizeof(U))); int* pi = &u->i; *pi = 3; int r = u->i; operator delete(u); return r - 3; }
