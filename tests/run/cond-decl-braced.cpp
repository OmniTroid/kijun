// expect: exit 13
// [stmt.pre]/1, [dcl.init.general]/15, [dcl.init.list]/1: a condition-declaration's braced-init-list, direct-list-initialization,
// and `= braced-init-list`, copy-list-initialization
struct P { int a; };
int main() {
  int s = 0, n = 2;
  if (int x{3}) s += x;
  if (int x = {4}) s += x;
  while (int k{n--}) s += k;
  for (int i = 0; int k = {1 - i}; ++i) s += k;
  if (const int& r{P{2}.a}) s += r;
  return s;
}
