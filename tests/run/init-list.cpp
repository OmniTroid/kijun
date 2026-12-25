// expect: exit 127
// [dcl.init.list], [dcl.init.aggr]: braced initializers of scalars and arrays
int g[4] = {1, 2};
int gz[3] = {};
int main() {
  int r = 0;
  int a{5}, b = {6}, z{};
  if (a == 5 && b == 6 && z == 0) r += 1;
  int v[4] = {1, 2, 3};                      // the rest is value-initialized, [dcl.init.aggr]/6
  if (v[0] + v[1] + v[2] == 6 && v[3] == 0) r += 2;
  int u[] = {7, 8, 9,};                      // the bound comes from the initializer, /10
  if (sizeof u / sizeof u[0] == 3 && u[2] == 9) r += 4;
  int m[2][3] = {{1, 2}, {4}};
  if (m[0][1] == 2 && m[0][2] == 0 && m[1][0] == 4 && m[1][2] == 0) r += 8;
  int e[2][2] = {1, 2, 3};                   // braces elided, /15
  if (e[0][1] == 2 && e[1][0] == 3 && e[1][1] == 0) r += 16;
  int w[][2] = {{1}, 2, 3, {4, 5}};
  if (sizeof w / sizeof w[0] == 3 && w[1][1] == 3 && w[2][0] == 4) r += 32;
  int* p[2] = {&a};
  if (*p[0] == 5 && p[1] == nullptr && g[1] == 2 && g[3] == 0 && gz[2] == 0) r += 64;
  return r;
}
