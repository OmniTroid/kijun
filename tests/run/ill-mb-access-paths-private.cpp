// expect: ill-formed
// [class.paths]/1, [class.access.base]/5: through both paths the static member of L is a private
// member of a base of D, so it is not accessible as a member of D
struct L { static int s; };
int L::s = 4;
struct A : private L { };
struct B : private L { };
struct D : A, B { };
int main() { return D::s; }
