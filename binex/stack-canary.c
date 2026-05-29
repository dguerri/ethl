// SPDX-License-Identifier: CC-BY-4.0
// Copyright (c) 2024-2026 Davide Guerri
//
// This file is licensed under the Creative Commons Attribution 4.0
// International License (CC BY 4.0).
// To view a copy of this license, visit https://creativecommons.org/licenses/by/4.0/

#include <stdio.h>

int fun1(int p1) {
  char buff[16];
  const int p2 = 2;
  return p1 + p1;
}

int main() {
  int res = fun1(4);
  printf("Hello World, %d\n", res);
  return 0;
}
