//
// Created by 10791 on 2023-02-15.
//

#ifndef FLEX_GPUSIM_PRINT_FLEX_GPUSIM_PRINT_H
#define FLEX_GPUSIM_PRINT_FLEX_GPUSIM_PRINT_H
//
// Created by 10791 on 2023-02-15.
//

#include <cstdio>
#include <iostream>
#include <string>

void print_logo();

void print_column(int rate);

void print_space(int num);
void print_dash(int num) ;
void print_line(int num);


void print_grid(const std::string& content, int num);
void print_content(const std::string &name,  const std::string &content, int num);

void print_colon(int num);
void print_graph(int l1_store_access_num, int l1_load_access_num, int l1_store_hit, int l1_load_hit, int l1_store_miss,
                 int l1_load_miss, int l1_store_next, int l1_load_next,
                 int l2_store_access_num, int l2_load_access_num, int l2_store_hit,int l2_load_hit, int l2_store_miss,
                 int l2_load_miss, int l2_store_next, int l2_load_next) ;
void print_cycle(int gpu_sim_cycle, int insts_excuted, int sm_gpu_sim_sycle);
#endif //FLEX_GPUSIM_PRINT_FLEX_GPUSIM_PRINT_H
