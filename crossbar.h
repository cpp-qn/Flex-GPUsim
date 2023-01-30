//
// Created by root on 22-10-25. //from gpusim
//

#ifndef FLEX_GPUSIM_CROSSBAR_H
#define FLEX_GPUSIM_CROSSBAR_H

#include <iostream>
#include <map>
#include <queue>
#include <vector>
#include "crossbar_latency_queue.h"
#include "mem_fetch.h"
#include <deque>
#include "config_reader.h"

enum Interconnect_type { REQ_NET = 0, REPLY_NET = 1, BYPASS_NET = 2 };

enum Arbiteration_type { NAIVE_RR = 0 };

struct inct_config {
    // config for local interconnect
    unsigned in_buffer_limit;
    unsigned out_buffer_limit;
    unsigned subnets;
    Arbiteration_type arbiter_algo;
};

class router {
public:
    static int sm_11_push; // in icnt_1
    static int sm_11_push_local;
    static int sm_11_push_forward_next;
    static int sm_11_push_forward_last;

    static int icnt_0_forward_sm_11;
    static int icnt_2_forward_sm_11;

    static std::vector<int> sm_11_to_id;
    static int icnt_1_bypass_sms_num[68];
protected:
    unsigned _n_shader, _n_mem, total_nodes;
    unsigned _gpm_num, gpm_n_shader, gpm_n_mem;
    unsigned in_buffer_limit, out_buffer_limit; // todo different out_buffer_limits ?
    unsigned next_node_id;       // used for RR arbit
    unsigned m_id;
    unsigned _gpm_id, router_id;
    enum Interconnect_type router_type;
    unsigned active_in_buffers, active_out_buffers;
    Arbiteration_type arbit_type;

    friend class LocalInterconnect;

    unsigned new_total_nodes;
    unsigned connect_buffer_width;
};

class xbar_router : protected router { //公有继承或者保护类继承
public:
    xbar_router(unsigned router_id, enum Interconnect_type m_type,
                unsigned n_shader, unsigned n_mem, unsigned gpm_id, unsigned gpm_num,
                const struct inct_config& m_localinct_config,
                std::vector<std::queue<Packet>> &in_buffers,
                std::vector<std::queue<Packet>> &out_buffers,
                std::vector<std::queue<Packet>> &out_buffers_next,
                std::vector<std::queue<Packet>> &out_buffers_last,
                std::vector<std::vector<bool>>  &issued_list);
    ~xbar_router();
    void Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
    void* Pop(unsigned ouput_deviceID);
    void Advance();

    bool Busy() const;
    bool Has_Buffer_In(unsigned input_deviceID, unsigned size);
    bool Has_Buffer_Out(int out_buffers_num, unsigned output_deviceID, unsigned size);
    int get_dst_GPM(unsigned output_deviceID); // -> int dst_GPM
    void make_path(Packet &packet);
    std::vector<std::queue<Packet>>* get_out_buffers(unsigned output_deviceID, int next_gpm_id, int* num);
    int get_id_in_out_buffers(unsigned out_buffers_num, unsigned output_deviceID);

private:
    void RR_Advance(); //这个是核心

    std::vector<std::queue<Packet>>& _in_buffers;
    std::vector<std::queue<Packet>>& _out_buffers;      // 0
    std::vector<std::queue<Packet>>& _out_buffers_next; // 1
    std::vector<std::queue<Packet>>& _out_buffers_last; // 2
    std::vector<std::vector<bool>>& _issued_list;
    std::vector<std::vector<std::vector<int>>> path_list = {
            {{0}, {1,1}, {2,2,1}, {3,3}},
            {{0,0}, {1}, {2,2}, {3,3,2}},
            {{0,0,3}, {1,1}, {2}, {3,2}}, //2 -> 0 , 2 -> 1, 2 -> 2, 2 -> 3
            {{0,0}, {1,1,0}, {2,2}, {3}}
    };

//protected:
//    unsigned _n_shader, _n_mem, total_nodes;
//    unsigned m_gpm_num, gpm_n_shader, gpm_n_mem;
//    unsigned in_buffer_limit, out_buffer_limit; // todo different out_buffer_limits ?
//    unsigned next_node_id;       // used for RR arbit
//    unsigned m_id;
//    unsigned m_gpm_id, router_id;
//    enum Interconnect_type router_type;
//    unsigned active_in_buffers, active_out_buffers;
//    Arbiteration_type arbit_type;
//
//    friend class LocalInterconnect;
//
//    unsigned new_total_nodes;
//    unsigned connect_buffer_width;
};

class xbar_bypass_router : protected router {
public:
    xbar_bypass_router(unsigned router_id, enum Interconnect_type m_type,
                unsigned n_shader, unsigned n_mem, unsigned gpm_id, unsigned gpm_num,
                const struct inct_config& m_localinct_config,
                std::vector<std::queue<Packet>> &in_buffers,
                std::vector<std::queue<Packet>> &out_buffers_to_sm,
                std::vector<std::queue<Packet>> &out_buffers_to_l2,
                std::vector<std::queue<Packet>> &out_buffers_bybass,
                std::vector<std::vector<bool>>  &issued_list);

    ~xbar_bypass_router() = default;//默认
    friend void xbar_router::Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
//    void* Pop(unsigned ouput_deviceID);
    void Advance();

//    bool Busy() const;
    friend bool xbar_router::Has_Buffer_In(unsigned input_deviceID, unsigned size);
    bool Has_Buffer_Out(int out_buffers_num, unsigned output_deviceID, unsigned size);
//    int get_dst_GPM(unsigned output_deviceID); // -> int dst_GPM
//    void make_path(Packet &packet);
    std::vector<std::queue<Packet>>* get_out_buffers(unsigned output_deviceID, int next_gpm_id, int* num);
    int get_id_in_out_buffers(unsigned out_buffers_num, unsigned output_deviceID);

private:
    void RR_Forward_Advance();

    friend class xbar_router;

    std::vector<std::queue<Packet>>& _in_buffers;
    std::vector<std::queue<Packet>>& _out_buffers_to_sm;  // 0
    std::vector<std::queue<Packet>>& _out_buffers_to_l2;  // 1
    std::vector<std::queue<Packet>>& _out_buffers_bybass; // 2
    std::vector<std::vector<bool>>& _issued_list;
}; //一个是内部转发，一个是块间转发

class LocalInterconnect {
public:
    explicit LocalInterconnect(const struct inct_config& m_localinct_config);
    ~LocalInterconnect();
    static LocalInterconnect* New(const struct inct_config& m_inct_config);
    void CreateInterconnect(unsigned n_shader, unsigned n_mem, unsigned gpm_id, unsigned gpm_num);
    void CreateBuffers();

    // node side functions
    void Init();
    void Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
    void* Pop(unsigned ouput_deviceID);
    void Advance();
    bool Busy() const;
    bool HasBuffer(unsigned deviceID, unsigned int size) const;
    std::vector<xbar_router*> getNet()
    {
        return net;
    }
    std::vector<std::vector<std::queue<Packet> > > getInbuffersList() //减少调用这些接口
    {
        return in_buffers_list;
    }
    std::vector<std::vector<std::queue<Packet> > > getOutbuffersList()
    {
        return out_buffers_list;
    }
    bool in_buffers_list_full(int buffer_rank, int node_rank, int buffer_size); //判断是否已满,是返回true
    void in_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt);
    void in_buffers_list_pop(int buffer_rank, int node_rank);
    Packet in_buffers_list_probe(int buffer_rank, int node_rank);
    bool in_buffers_list_empty(int buffer_rank, int node_rank); //判断是否为空,空则返回true
    bool out_buffers_list_full(int buffer_rank, int node_rank, int buffer_size);
    void out_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt);
    void out_buffers_list_pop(int buffer_rank, int node_rank);
    Packet out_buffers_list_probe(int buffer_rank, int node_rank);
    bool out_buffers_list_empty(int buffer_rank, int node_rank);

protected:
    const inct_config& m_inct_config;
    unsigned n_shader, n_mem;
    unsigned gpm_n_shader, gpm_n_mem;
    unsigned connect_buffer_width;
    unsigned gpm_id, gpm_num;
    unsigned n_subnets;
    std::vector<xbar_router*> net;
    std::vector<xbar_bypass_router*> bypass_net;
    std::vector<std::vector<std::queue<Packet>>> in_buffers_list;
    std::vector<std::vector<std::queue<Packet>>> out_buffers_list;
    std::vector<std::vector<bool>> issued_list;
};

//class crossbar_latency_queue;

class MCM_icnt { //初始化函数
public:
    MCM_icnt(inct_config& g_icnt_config, unsigned n_shader, unsigned n_mem, unsigned gpm_num, std::map<std::string, int>
            & crossbar_config) : m_inct_config(g_icnt_config), n_shader(n_shader), n_mem(n_mem), gpm_num(gpm_num) {
        n_subnets = m_inct_config.subnets;
        m_icnts.resize(gpm_num);
        for (int i = 0; i < gpm_num; i++) {
            m_icnts[i] = LocalInterconnect::New(m_inct_config);
            m_icnts[i]->CreateInterconnect(n_shader, n_mem, i, gpm_num);
        }
        m_icnt_latency_queues.resize(2);
        m_icnt_latency_queues[0].resize(gpm_num);
        m_icnt_latency_queues[1].resize(gpm_num);
        for (int i = 0; i < gpm_num; i++)
        {
            m_icnt_latency_queues[0][i] = new crossbar_latency_queue(crossbar_config, n_shader, n_mem);
            m_icnt_latency_queues[1][i] = new crossbar_latency_queue(crossbar_config, n_shader, n_mem);
        }
    }
    ~MCM_icnt();
    // 必须通过参数列表初始化 //const&
    //void Init();
    void icnt_cycle();
    void icnt_connect_cycle();
    bool HasBuffer(unsigned deviceID, unsigned int size) const;
//    bool Busy() const; //这个不道有啥用先不管

    void Push(unsigned input_deviceID, unsigned output_deviceID, void* data,
              unsigned int size);
    void* Pop(unsigned output_deviceID); //开始修改
    int get_gpm_num (unsigned output_deviceID) const;
protected:
    std::vector<LocalInterconnect*> m_icnts;
    std::vector<std::vector<crossbar_latency_queue*>> m_icnt_latency_queues; //0:gpm0<->gpm1, 1:gpm1<->gpm2, 以此类推
    const inct_config& m_inct_config;
    unsigned n_shader, n_mem;
    unsigned n_subnets;
    unsigned gpm_num;
};

#endif //FLEX_GPUSIM_CROSSBAR_H
