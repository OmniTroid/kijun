// expect: exit 0
// [expr.new]/24, [dcl.init.general]/9, /5 (S81): new B() value-initializes, so zero-initializes, the object with dynamic storage
// duration, its padding bits included, which [basic.indet]/1 made indeterminate when the storage was obtained
struct B { unsigned a : 3; };
int main() { B* p = new B(); int r = *static_cast<unsigned char*>(static_cast<void*>(p)); delete p; return r; }
