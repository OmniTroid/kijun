// expect: exit 21
// [dcl.array], [conv.array]
int main() {
  int m[2][3];
  int k = 0;
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 3; j++) m[i][j] = ++k;
  return m[0][0] + m[0][1] + m[0][2] + m[1][0] + m[1][1] + m[1][2];
}
