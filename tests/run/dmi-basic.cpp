// expect: exit 255
// Default member initializers: default-initialization uses them and leaves the other
// members alone ([class.base.init]/9, [class.default.ctor]/4); aggregate initialization uses
// them for members without a clause, else {} ([dcl.init.aggr]/6); value-initialization
// zeroes, then uses them ([dcl.init.general]/9)
int g = 7;
struct S {
  int a = 1;
  int b = a + 10;          // an earlier member, initialized first ([dcl.init.aggr]/8)
  int c{3};
  int arr[3] = {9, 8};     // the rest of the array is zero
  char s[4] = "ab";
  int& r = g;              // a reference member with a default member initializer
  int later = twice();     // a member function, declared later ([class.mem.general]/10)
  int twice() const { return a * 2; }
};
struct In { int x = 5; int y; };
struct Out { In in; In in2{7}; int z; };
int main() {
  int r = 0;
  S s;
  if (s.a == 1 && s.b == 11 && s.c == 3 && s.arr[0] == 9 && s.arr[1] == 8 && s.arr[2] == 0) r += 1;
  if (s.s[1] == 'b' && s.s[3] == 0 && &s.r == &g && s.later == 2) r += 2;
  S t = {4};
  if (t.a == 4 && t.b == 14 && t.c == 3 && t.later == 8) r += 4;
  S u{.b = 5};
  if (u.a == 1 && u.b == 5 && u.arr[0] == 9) r += 8;
  Out o;                    // members of class type use their own default member initializers
  if (o.in.x == 5 && o.in2.x == 7 && o.in2.y == 0) r += 16;
  Out p{};                  // value-initialized: what has no initializer is zero
  if (p.in.x == 5 && p.in.y == 0 && p.z == 0) r += 32;
  In arr[3] = {{1}};
  if (arr[0].x == 1 && arr[1].x == 5 && arr[2].x == 5 && arr[2].y == 0) r += 64;
  if (S().b == 11 && S{}.later == 2 && In().x == 5) r += 128;
  return r;
}
