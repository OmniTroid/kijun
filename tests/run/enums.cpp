// expect: exit 255
// [dcl.enum]: unscoped and scoped enumerations
enum Color { red, yellow, green = 20, blue };
enum class Dir : unsigned char { up, down = 200, left };
enum Wide { big = 0x100000000 };
enum Neg { minus = -1, zero, plus };
enum { anon = 7 };
Color next(Color c) { return c == red ? yellow : red; }
int main() {
  int r = 0;
  Color c = green;
  if (red == 0 && yellow == 1 && blue == 21 && c == 20 && Color::blue == blue) r += 1;
  int i = c;                                  // [conv.integral]/1: unscoped converts
  if (i + red == 20 && c + 1 == 21 && sizeof(Color) == 4 && sizeof(c + 1) == sizeof(int)) r += 2;
  Dir d = Dir::down;
  if (d == Dir::down && d != Dir::up && d > Dir::up && sizeof(Dir) == 1) r += 4;
  if (static_cast<int>(d) == 200 && static_cast<int>(Dir::left) == 201) r += 8;
  if (sizeof(Wide) == 8 && sizeof(big + 0) == 8 && minus < zero && plus == 1) r += 16;
  switch (c) { case red: break; case green: r += 32; break; default: break; }
  switch (d) { case Dir::up: break; case Dir::down: r += 64; break; case Dir::left: break; }
  Color e = static_cast<Color>(3);            // within the range of values, not an enumerator
  Dir f{201};                                 // [dcl.init.list]/3: fixed underlying type
  Color z{};
  Color arr[2] = {blue, next(red)};
  enum Local { a = sizeof(int), b = a * 2, cc };
  const Color& ref = c;
  if (e == 3 && f == Dir::left && z == red && arr[0] == blue && arr[1] == yellow && cc == 9 && anon == 7 &&
      ref == green && static_cast<Dir>(456) == Dir::down)
    r += 128;
  return r;
}
