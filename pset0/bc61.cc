#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

int count_bytes() {
    int c;
    int count = 0;
    while ((c = fgetc(stdin)) != EOF && c != '\n') { // stdin here just invokes a keyboard input and uses it as a variable
        count += 1; }
    return count;

}

int main() {
    int ct = count_bytes();

    std::cout << ct << "\n";
}