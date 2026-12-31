// expect: exit 0
// [dcl.init.general]/9, /5 (S81): an automatic B value-initialized by B() is zero-initialized, its padding bits included
struct B { unsigned a : 3; };
int main() { B b = B(); return *static_cast<unsigned char*>(static_cast<void*>(&b)); }
