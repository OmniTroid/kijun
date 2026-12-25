// expect: exit 0
// [dcl.fct.def.delete]/2: a deleted destructor is only an error where it is potentially invoked
// ([class.dtor]/14); declaring a function returning the class or a pointer to it does not invoke it.
struct X { ~X() = delete; int v; };
X f();
X* p = nullptr;
int main() { return p ? 1 : 0; }
