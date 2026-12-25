// expect: not in the reference yet
// a polymorphic class used as a virtual base class ([class.virtual]/1, [class.mi]/4) is not in the
// reference yet
struct V { virtual ~V() { } int v = 3; };
struct D : virtual V { };
int main() { D d; return d.v - 3; }
