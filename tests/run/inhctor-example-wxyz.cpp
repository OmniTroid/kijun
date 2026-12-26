// expect: exit 0
// [class.inhctor.init]/1, its first example: Z inherits W(int) through Y and X; Z's virtual base class W is
// initialized by W(0), and Y and X as by their defaulted default constructors, so X() = delete is not invoked
extern "C" int putchar(int);
struct W { W(int) { putchar('W'); } };
struct X : virtual W { using W::W; X() = delete; };
struct Y : X { using X::X; };
struct Z : Y, virtual W { using Y::Y; };
Z z(0);
int main() { putchar('\n'); return 0; }
