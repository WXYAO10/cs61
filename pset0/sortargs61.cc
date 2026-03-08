#include <cstring>
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <iostream>

int main(int argc, char* argv[]){
    if (argc == 2) {
        std::cout << *argv[0];
    }


    for (int j = 2; j < argc; j++) {
        int k = j;
        while (k > 1 && strcmp(argv[k], argv[k-1]) < 0) {
            char* tempc = argv[k-1];
            argv[k-1] = argv[k];
            argv[k] = tempc;
            k--;
        }
    }

    for (int i=1; i < argc; i++) {
        std::cout << *argv[i] << "\n";

    }


}