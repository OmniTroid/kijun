// expect: exit 0
// [dcl.init.aggr]/15: clauses appertain to elements across three dimensions
extern "C" int putchar(int);
void show(int v) { putchar('0' + v / 10); putchar('0' + v % 10); putchar(' '); }
int main() {
  int a[2][2][2] = {1, 2, {3}, 4, {5}, {6, 7}};
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++)
      for (int k = 0; k < 2; k++) show(a[i][j][k]);
  putchar('\n');
  int b[][2][2] = {{1}, 2, 3, {4}, {{5}}, 6};
  show(sizeof b / sizeof b[0]);
  for (unsigned i = 0; i < sizeof b / sizeof b[0]; i++)
    for (int j = 0; j < 2; j++)
      for (int k = 0; k < 2; k++) show(b[i][j][k]);
  putchar('\n');
  char s[][3] = {"ab", {'c'}, 'd', 'e', 'g', "f"};
  show(sizeof s / sizeof s[0]);
  for (unsigned i = 0; i < sizeof s / sizeof s[0]; i++)
    for (int k = 0; k < 3; k++) show(s[i][k] % 100);
  putchar('\n');
  return 0;
}
