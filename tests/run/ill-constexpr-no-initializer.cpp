// expect: ill-formed
// [dcl.constexpr]/6's example: `constexpr pixel origin;` (initializer missing)
struct pixel { int x, y; };
constexpr pixel origin;
int main() { return 0; }
