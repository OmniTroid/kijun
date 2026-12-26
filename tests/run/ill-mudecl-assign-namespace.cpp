// expect: ill-formed
// [namespace.udecl]/1, [over.assign]/1: an assignment operator is a non-static member function, so the
// search for operator= in a namespace finds nothing
namespace N { struct B { }; }
struct D : N::B { using N::operator=; };
int main() { return 0; }
