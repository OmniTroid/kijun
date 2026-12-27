// expect: ill-formed
// [dcl.constexpr]/1's example: `constexpr struct pixel { ... };` (pixel is a type)
constexpr struct pixel {
  int x;
  int y;
};
int main() { return 0; }
