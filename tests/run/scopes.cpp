// expect: exit 7
// [basic.scope.block]: an inner declaration hides the outer one
int x = 1;
int main() {
  int r = x;                                // 1
  int x = 2;
  { int x = 4; r += x; }                    // 5
  return r + x;                             // 7
}
