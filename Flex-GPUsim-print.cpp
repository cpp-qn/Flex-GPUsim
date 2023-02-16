//
// Created by 10791 on 2023-02-15.
//

#include "Flex-GPUsim-print.h"
#include <cstdio>
#include <iostream>
#include <string>

void print_logo() {
    std::cout << "Flex-GPUsim2.0" << std::endl;
    std::cout << "  _____ _                 ____ ____  _   _     _           ____    ___" << std::endl;
    std::cout << " |  ___| | _____  __     / ___|  _ \\| | | |___(_)_ __ ___ |___ \\  / _ \\" << std::endl;
    std::cout << " | |_  | |/ _ \\ \\/ /____| |  _| |_) | | | / __| | '_ ` _ \\  __) || | | |" << std::endl;
    std::cout << " |  _| | |  __/>  <_____| |_| |  __/| |_| \\__ \\ | | | | | |/ __/ | |_| |" << std::endl;
    std::cout << " |_|   |_|\\___/_/\\_\\     \\____|_|    \\___/|___/_|_| |_| |_|_____(_)___/" << std::endl;
}

void print_column(int rate) {
    int num = rate * 30;
    std::cout << "[";
    for (int i = 0; i < num; ++i)
    {
        std::cout << "#";
    }
    for (int i = 0; i < 30 - num; ++i)
    {
        std::cout << "-";
    }

    std::cout << "]";
}

void print_space(int num) {
    for (int i = 0; i < num; ++i)
    {
//        std::cout << " ";
        printf(" \0");
    }
}
void print_dash(int num) {
    for (int i = 0; i < num; ++i)
    {
        std::cout << "-";
    }
}
void print_line(int num){

    std::cout << "+";
    print_dash(num - 2);
    std::cout << "+";
}


void print_grid(const std::string& content, int num) {
    std::cout << "|";
    print_space((num - 2 - content.length()) / 2);
    std::cout << content;
    print_space((num - 1 - content.length()) / 2);
}
void print_content(const std::string &name,  const std::string &content, int num) {
    std::string s = "$ " + name + " : " + content;
    print_space((num - 2 - s.length()) / 2);
    std::cout << s;
    print_space((num - 1 - s.length()) / 2);
}

void print_colon(int num) {
    for (int i = 0; i < num; ++i)
    {
        std::cout << ":";
    }
}
void print_graph(int l1_store_access_num, int l1_load_access_num, int l1_store_hit, int l1_load_hit, int l1_store_miss,
                 int l1_load_miss, int l1_store_next, int l1_load_next,
                int l2_store_access_num, int l2_load_access_num, int l2_store_hit,int l2_load_hit, int l2_store_miss,
                int l2_load_miss, int l2_store_next, int l2_load_next) {
    int gap = 23;
    int gap1 = 42;

    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");

    print_grid("L1 Cache", 80);
    std::cout << "|";
    print_space(gap);
    print_grid("L2 Cache", 80);
    std::cout << "|" << std::endl;

    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");

    print_grid("", 30);
    print_grid("Store", 25);
    print_grid("Load", 25);
    std::cout << "  |";
    print_space(gap);
    print_grid("", 30);
    print_grid("Store", 25);
    print_grid("Load", 25);
    std::cout << "  |" << std::endl;

    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");

    print_grid("Access Num", 30);
    print_grid(std::to_string(l1_store_access_num), 25);
    print_grid(std::to_string(l1_load_access_num), 25);
    std::cout << "  |";
    print_space(gap);
    print_grid("Access Num", 30);
    print_grid(std::to_string(l2_store_access_num), 25);
    print_grid(std::to_string(l2_load_access_num), 25);
    std::cout << "  |" << std::endl;


    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");

    print_grid("Sector Hit", 30);
    print_grid(std::to_string(l1_store_hit), 25);
    print_grid(std::to_string(l1_load_hit), 25);
    std::cout << "  |";
    print_space(gap);
    print_grid("Sector Hit", 30);
    print_grid(std::to_string(l2_store_hit), 25);
    print_grid(std::to_string(l2_load_hit), 25);
    std::cout << "  |" << std::endl;

    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");

    print_grid("Sector Miss", 30);
    print_grid(std::to_string(l1_store_miss), 25);
    print_grid(std::to_string(l1_load_miss), 25);
    std::cout << "  |";
    print_space(gap);
    print_grid("Sector Miss", 30);
    print_grid(std::to_string(l2_store_miss), 25);
    print_grid(std::to_string(l2_load_miss), 25);
    std::cout << "  |" << std::endl;

    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");

    print_grid("Sector to Next", 30);
    print_grid(std::to_string(l1_store_next), 25);
    print_grid(std::to_string(l1_load_next), 25);
    std::cout << "  |";
    print_space(gap);
    print_grid("Sector to Next", 30);
    print_grid(std::to_string(l2_store_next), 25);
    print_grid(std::to_string(l2_load_next), 25);
    std::cout << "  |" << std::endl;

    print_line(80);
    print_space(gap);
    print_line(80);
    puts("");
}
void print_cycle(int gpu_sim_cycle, int insts_excuted, int sm_gpu_sim_sycle){
print_colon(183);
    puts("");

print_colon(2);
print_space(179);
print_colon(2);
    puts("");

print_colon(2);
print_content("GPU Simulate Cycles", std::to_string(gpu_sim_cycle), 62);
print_content("Instructions Executed", std::to_string(insts_excuted), 62);
print_content("SM GPU Simulate Cycles", std::to_string(sm_gpu_sim_sycle), 61);
print_colon(2);
    puts("");

print_colon(2);
print_space(179);
print_colon(2);
    puts("");

print_colon(183);
puts("\n");
}