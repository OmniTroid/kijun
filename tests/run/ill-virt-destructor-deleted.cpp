// expect: ill-formed
// [class.virtual]/17: a deleted destructor does not override a virtual destructor that is not deleted
struct B { virtual ~B() {} };
struct D : B { ~D() = delete; };
int main() { return 0; }
