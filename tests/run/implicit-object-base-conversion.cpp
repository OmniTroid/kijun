// expect: exit 0
// [conv.ptr]/3, [intro.object]/13 (S68): a pointer to a derived class into storage operator new returned, converted to a pointer
// to its base class before any access: the conversion's definedness depends on the object, so implicit object creation's choice
// is made there, an object of the derived class
struct B { int x; };
struct D : B { int y; };
int main() { D* d = static_cast<D*>(operator new(sizeof(D))); B* b = d; b->x = 1; d->y = 2; int r = d->x + b->x + d->y; operator delete(d); return r - 4; }
