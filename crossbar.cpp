//
// Created by root on 22-10-25. //from gpu-sim
//

#include "crossbar.h"
int router::sm_11_push = 0; // in icnt_1
int router::sm_11_push_local = 0;
int router::sm_11_push_forward_next = 0;
int router::sm_11_push_forward_last = 0;
int router::icnt_0_forward_sm_11 = 0;
int router::icnt_2_forward_sm_11 = 0;
std::vector<int> router::sm_11_to_id;
int router::icnt_1_bypass_sms_num[68] = {0};
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

xbar_router::xbar_router(unsigned router_id, enum Interconnect_type m_type,
                         unsigned n_shader, unsigned n_mem,  unsigned gpm_id, unsigned gpm_num,
                         const struct inct_config& m_localinct_config,
                         std::vector<std::queue<Packet>> &in_buffers,
                         std::vector<std::queue<Packet>> &out_buffers,
                         std::vector<std::queue<Packet>> &out_buffers_next,
                         std::vector<std::queue<Packet>> &out_buffers_last,
                         std::vector<std::vector<bool>>  &issued_list) :
        _in_buffers(in_buffers), _out_buffers(out_buffers),
        _out_buffers_next(out_buffers_next), _out_buffers_last(out_buffers_last), _issued_list(issued_list) {
    m_id = router_id;
    router_type = m_type;
    _n_mem = n_mem;
    _n_shader = n_shader;
    total_nodes = n_shader + n_mem;
    _gpm_num = gpm_num;
    _gpm_id = gpm_id;
    gpm_n_shader = _n_shader / _gpm_num;
    gpm_n_mem = _n_mem / _gpm_num;
    new_total_nodes = gpm_n_shader * gpm_n_mem;
    in_buffer_limit = m_localinct_config.in_buffer_limit;
    out_buffer_limit = m_localinct_config.out_buffer_limit;
    arbit_type = m_localinct_config.arbiter_algo;
    next_node_id = 0;
    if (m_type == REQ_NET) {
        active_in_buffers = gpm_n_shader;
        active_out_buffers = gpm_n_mem;
    } else if (m_type == REPLY_NET) {
        active_in_buffers = gpm_n_mem;
        active_out_buffers = gpm_n_shader;
    }
    connect_buffer_width = 68+44; // gpm_n_shader + gpm_n_mem;
}

xbar_router::~xbar_router() {}

void xbar_router::Push(unsigned input_deviceID, unsigned output_deviceID,
                       void* data, unsigned int size) {
    int rank_in_gpm = (input_deviceID < _n_shader) ? (input_deviceID % gpm_n_shader) :
                      ((input_deviceID - _n_shader) % gpm_n_mem);
    _in_buffers[rank_in_gpm].push(Packet(data, output_deviceID));
}

void* xbar_router::Pop(unsigned output_deviceID) { // todo 简化完毕
    void* data = NULL;
    unsigned gpm_rank;
    int rank_in_gpm = (output_deviceID < _n_shader) ? (output_deviceID % gpm_n_shader) :
                      ((output_deviceID - _n_shader) % gpm_n_mem);
    if (!_out_buffers[rank_in_gpm].empty()) {
        data = _out_buffers[rank_in_gpm].front().data;
        _out_buffers[rank_in_gpm].pop();
    }
    return data;
}

bool xbar_router::Has_Buffer_In(unsigned input_deviceID, unsigned size) {
    bool has_buffer =
            (_in_buffers[input_deviceID].size() + size <= in_buffer_limit);
    return has_buffer;
}

bool xbar_router::Has_Buffer_Out(int out_buffers_num, unsigned output_deviceID, unsigned size) {
    if (out_buffers_num == 0) {
        return (_out_buffers[output_deviceID].size() + size <= out_buffer_limit);
    }
    else if (out_buffers_num == 1) {
        return (_out_buffers_next[output_deviceID].size() + size <= out_buffer_limit);
    }
    else if (out_buffers_num == 2) {
        return (_out_buffers_last[output_deviceID].size() + size <= out_buffer_limit); //引用类型
    }
}

void xbar_router::Advance() {
    if (arbit_type == NAIVE_RR)
        RR_Advance();
    else
       abort();
}

void xbar_bypass_router::Advance() {
    if (arbit_type == NAIVE_RR)
        RR_Forward_Advance();
    else
        abort();
}

void xbar_router::RR_Advance() {
    bool active = false;
//    std::vector<std::vector<bool>> issued_list;
//    for (unsigned i = 0; i < 3; ++i) {
//        unsigned m_total_nodes = (i == 0) ? active_out_buffers :
//                                 connect_buffer_width;
//        std::vector<bool> (m_issued)(m_total_nodes, false);
//        issued_list.push_back(m_issued);
//    }
    unsigned conflict_sub = 0;
    unsigned reqs = 0;

    for (unsigned i = 0; i < active_in_buffers; ++i) {
        unsigned node_id = (i + next_node_id) % active_in_buffers;

        if (!_in_buffers[node_id].empty()) {
            active = true;
            Packet _packet = _in_buffers[node_id].front();
            //
            mem_fetch* mf = ((mem_fetch*)_packet.data);
            if (mf->m_sector_address == 140209114522880) {
                printf("mother fucker!\n");
                printf("mf->m_sm_id == %d\nmf->m_src_block_id == %d\nnode_id == %d\n", mf->m_sm_id, mf->m_src_block_id, node_id);
            }
//            if (mf && mf->m_sm_id == 66 && mf->m_src_block_id == 66 && node_id == 49) {
//                printf("getin_xbar_now! : %llu\n", mf->m_sector_address);
//                if (mf->m_sector_address == 140209114522880) {
//                    printf("mother fucker!\n");
//                }
//            }
            make_path(_packet);
//            unsigned _packet_out_id = get_dst_GPM(_packet.output_deviceID);
//            if (_packet.path.empty()) {}; //todo something? not good to put the defines(but)here
            //
            int out_buffers_num = 0;
            int * m_out_buffers_num = &out_buffers_num;
            auto* out_buffers = get_out_buffers(_packet.output_deviceID,
                                              _packet.path.front(), m_out_buffers_num);
            _packet.path.pop();
            //
            if (((mem_fetch*)_packet.data)->m_sm_id == 11) {
                sm_11_push++;
                if (out_buffers_num == 0) sm_11_push_local++;
                if (out_buffers_num == 1) sm_11_push_forward_next++;
                if (out_buffers_num == 2) sm_11_push_forward_last++;
                sm_11_to_id.push_back(_packet.output_deviceID);
            }
            //
            int id_in_out_buffers =
                    get_id_in_out_buffers(out_buffers_num, _packet.output_deviceID);
            //
            int issued_num = (out_buffers_num == 0) ? 0 :
                             (out_buffers_num == 1) ? 3 :
                             (out_buffers_num == 2) ? 2 : 0;
            //
            if (Has_Buffer_Out(out_buffers_num, id_in_out_buffers, 1)) {
                if (!_issued_list[issued_num][id_in_out_buffers]) {
                    (*out_buffers)[id_in_out_buffers].push(_packet);
                    _in_buffers[node_id].pop();
                    _issued_list[issued_num][id_in_out_buffers] = true;
                    reqs++;
                } else
                    conflict_sub++;
            } else {
                if (_issued_list[issued_num][id_in_out_buffers]) conflict_sub++;
            }
        }
    }
    next_node_id = (++next_node_id % new_total_nodes);
}

bool xbar_router::Busy() const { //为什么这样判断
    for (unsigned i = 0; i < gpm_n_shader; ++i) {
        if (!_in_buffers[i].empty()) return true;
    }
    for (unsigned i = 0; i < gpm_n_mem; ++i) {
        if (!_out_buffers[i].empty()) return true;
    }
    return false;
}

int xbar_router::get_dst_GPM(unsigned output_deviceID) {
    if (output_deviceID >= 0+gpm_n_shader*0 && output_deviceID < gpm_n_shader*0+gpm_n_shader ||
        output_deviceID >= _n_shader+gpm_n_mem*0+0 && output_deviceID < _n_shader+gpm_n_mem*0+gpm_n_mem) {
        return 0;
    }
    if (output_deviceID >= 0+gpm_n_shader*1 && output_deviceID < gpm_n_shader*1+gpm_n_shader ||
        output_deviceID >= _n_shader+gpm_n_mem*1+0 && output_deviceID < _n_shader+gpm_n_mem*1+gpm_n_mem) {
        return 1;
    }
    if (output_deviceID >= 0+gpm_n_shader*2 && output_deviceID < gpm_n_shader*2+gpm_n_shader ||
        output_deviceID >= _n_shader+gpm_n_mem*2+0 && output_deviceID < _n_shader+gpm_n_mem*2+gpm_n_mem) {
        return 2;
    }
    if (output_deviceID >= 0+gpm_n_shader*3 && output_deviceID < gpm_n_shader*3+gpm_n_shader ||
        output_deviceID >= _n_shader+gpm_n_mem*3+0 && output_deviceID < _n_shader+gpm_n_mem*3+gpm_n_mem) {
        return 3;
    }
}

void xbar_router::make_path(Packet &packet) {
    int dst_gpm_id = get_dst_GPM(packet.output_deviceID);
    int path_len = path_list[_gpm_id][dst_gpm_id].size();
    while (path_len--) {
        packet.path.push(path_list[_gpm_id][dst_gpm_id][path_len]);
    }
}

std::vector<std::queue<Packet>>* xbar_router::get_out_buffers(unsigned output_deviceID, int next_gpm_id, int* num) {

//    int _next_gpm_id = get_dst_GPM(output_deviceID);
    if (_gpm_id == next_gpm_id) {
//        buffers = (std::vector<std::queue<Packet>>*) &_out_buffers;
        *num = 0;
        return (std::vector<std::queue<Packet>>*) &_out_buffers;
    }
    else if (next_gpm_id - _gpm_id == 1 || _gpm_id == 3 && next_gpm_id == 0) {
//        buffers = (std::vector<std::queue<Packet>>*) &_out_buffers_next;
        *num = 1;
        return (std::vector<std::queue<Packet>>*) &_out_buffers_next;
    }
    else if (_gpm_id - next_gpm_id == 1 || _gpm_id == 0 && next_gpm_id == 3) {
//        buffers = (std::vector<std::queue<Packet>>*) &_out_buffers_last;
        *num = 2;
        return (std::vector<std::queue<Packet>>*) &_out_buffers_last;
    }
}

int xbar_router::get_id_in_out_buffers(unsigned out_buffers_num, unsigned output_deviceID) {
    // todo : just temp num as sms
    if (out_buffers_num == 0) {
        if (output_deviceID < _n_shader) {
            return output_deviceID % gpm_n_shader;
        }
        else {
            return (output_deviceID - _n_shader) % gpm_n_mem;
        }
    }
    else {
        return output_deviceID;
//        if (output_deviceID < _n_shader) {
//            return output_deviceID % gpm_n_shader;
//        }
//        else {
//            return (output_deviceID - _n_shader) % gpm_n_mem + gpm_n_shader;
//        }
    }
}

xbar_bypass_router::xbar_bypass_router(unsigned router_id, enum Interconnect_type m_type,
                         unsigned n_shader, unsigned n_mem,  unsigned gpm_id, unsigned gpm_num,
                         const struct inct_config& m_localinct_config,
                         std::vector<std::queue<Packet>> &in_buffers,
                         std::vector<std::queue<Packet>> &out_buffers_to_sm,
                         std::vector<std::queue<Packet>> &out_buffers_to_l2,
                         std::vector<std::queue<Packet>> &out_buffers_bybass,
                         std::vector<std::vector<bool>>  &issued_list) :
        _in_buffers(in_buffers), _out_buffers_to_sm(out_buffers_to_sm),
        _out_buffers_to_l2(out_buffers_to_l2), _out_buffers_bybass(out_buffers_bybass), _issued_list(issued_list) {
    m_id = router_id;
    router_type = m_type;
    _n_mem = n_mem;
    _n_shader = n_shader;
    total_nodes = n_shader + n_mem;
    _gpm_num = gpm_num;
    _gpm_id = gpm_id;
    gpm_n_shader = _n_shader / _gpm_num;
    gpm_n_mem = _n_mem / _gpm_num;
    new_total_nodes = gpm_n_shader + gpm_n_mem;
    in_buffer_limit = m_localinct_config.in_buffer_limit;
    out_buffer_limit = m_localinct_config.out_buffer_limit;
    arbit_type = m_localinct_config.arbiter_algo;
    next_node_id = 0;
    active_in_buffers = gpm_n_mem;
    connect_buffer_width = 68+44; // gpm_n_shader + gpm_n_mem;
}

bool xbar_bypass_router::Has_Buffer_Out(int out_buffers_num, unsigned output_deviceID, unsigned size) {
    if (out_buffers_num == 0) {
        return (_out_buffers_to_sm[output_deviceID].size() + size <= out_buffer_limit);
    }
    else if (out_buffers_num == 1) {
        return (_out_buffers_to_l2[output_deviceID].size() + size <= out_buffer_limit);
    }
    else if (out_buffers_num == 2) {
        return (_out_buffers_bybass[output_deviceID].size() + size <= out_buffer_limit); //引用类型
    }
}

void xbar_bypass_router::RR_Forward_Advance() {
    bool active = false;
//    std::vector<std::vector<bool>> issued_list;
//    for (unsigned i = 0; i < 3; ++i) {
//        unsigned m_total_nodes = (i == 0) ? _n_shader :
//                                 (i == 1) ? _n_mem :
//                                 connect_buffer_width;
//        std::vector<bool> (m_issued)(m_total_nodes, false);
//        issued_list.push_back(m_issued);
//    }
    unsigned conflict_sub = 0;
    unsigned reqs = 0;

    for (unsigned i = 0; i < connect_buffer_width; ++i) {
        unsigned node_id = (i + next_node_id) % connect_buffer_width;

        if (!_in_buffers[node_id].empty()) {
            active = true;
            Packet _packet = _in_buffers[node_id].front();
            if (_packet.path.empty()) {}; //todo something? not good to put the defines(but)here
            //
            if (((mem_fetch*)_packet.data)->m_sm_id == 11) {
                if (_gpm_id == 0) icnt_0_forward_sm_11++;
                if (_gpm_id == 2) icnt_2_forward_sm_11++;
            }
            if (_gpm_id == 1) {
                icnt_1_bypass_sms_num[((mem_fetch*)_packet.data)->m_sm_id]++;
            }
            //
            int out_buffers_num = 0;
            int * m_out_buffers_num = &out_buffers_num;
            auto* out_buffers = get_out_buffers(_packet.output_deviceID,
                                                _packet.path.front(), m_out_buffers_num);
            _packet.path.pop();
            //
            int id_in_out_buffers =
                    get_id_in_out_buffers(out_buffers_num, _packet.output_deviceID);
            //
            int issued_num = (out_buffers_num == 0) ? 0 :
                             (out_buffers_num == 1) ? 1 :
                             (out_buffers_num == 2) ?
                             (m_id == 2) ? 3 :
                             (m_id == 3) ? 2 : 0 : 0;
            //
            if (Has_Buffer_Out(out_buffers_num, id_in_out_buffers, 1)) {
                if (!_issued_list[issued_num][id_in_out_buffers]) {
                    (*out_buffers)[id_in_out_buffers].push(_packet);
                    _in_buffers[node_id].pop();
                    _issued_list[issued_num][id_in_out_buffers] = true;
                    reqs++;
                } else
                    conflict_sub++;
            } else {
                if (_issued_list[issued_num][id_in_out_buffers]) conflict_sub++;
            }
        }
    }
    next_node_id = (++next_node_id % connect_buffer_width);
}

std::vector<std::queue<Packet>>* xbar_bypass_router::get_out_buffers(unsigned output_deviceID, int next_gpm_id, int* num) {

    if (_gpm_id == next_gpm_id) {
        if (output_deviceID < _n_shader) {
            *num = 0;
            return (std::vector<std::queue<Packet>>*) &_out_buffers_to_sm;
        }
        else {
            *num = 1;
            return (std::vector<std::queue<Packet>>*) &_out_buffers_to_l2;
        }
    }
    else {
        *num = 2;
        return (std::vector<std::queue<Packet>>*) &_out_buffers_bybass;
    }
}

int xbar_bypass_router::get_id_in_out_buffers(unsigned out_buffers_num, unsigned output_deviceID) {
    if (out_buffers_num == 0) { //确定 in / out buffers 的 id
        return output_deviceID % gpm_n_shader;
    }
    if (out_buffers_num == 1) {
        return (output_deviceID - _n_shader) % gpm_n_mem;
    }
    if (out_buffers_num == 2) {
        return output_deviceID;
//        if (output_deviceID < _n_shader) {
//            return output_deviceID % active_out_buffers;
//        }
//        else {
//            return (output_deviceID - _n_shader) % gpm_n_mem + gpm_n_shader;
//        }
    }
}

//xbar_bypass_router::~xbar_bypass_router() {
//
//}

// assume all the packets are one flit
#define LOCAL_INCT_FLIT_SIZE 40

LocalInterconnect* LocalInterconnect::New(
        const struct inct_config& m_localinct_config) {
    auto* icnt_interface = new LocalInterconnect(m_localinct_config);

    return icnt_interface;
}

LocalInterconnect::LocalInterconnect(
        const struct inct_config& m_localinct_config)
        : m_inct_config(m_localinct_config) {
    n_shader = 0;
    n_mem = 0;
    gpm_num = 0;
    n_subnets = m_localinct_config.subnets;
}

LocalInterconnect::~LocalInterconnect() {
    for (unsigned i = 0; i < m_inct_config.subnets; ++i) {
        delete net[i];
    }
}

void LocalInterconnect::CreateInterconnect(unsigned m_n_shader,
                                           unsigned m_n_mem, unsigned m_gpm_id, unsigned m_gpm_num) {
    n_shader = m_n_shader;
    n_mem = m_n_mem;
    gpm_num = m_gpm_num;
    gpm_id = m_gpm_id;
    gpm_n_shader = m_n_shader / m_gpm_num;
    gpm_n_mem = m_n_mem / m_gpm_num;
    connect_buffer_width = 68+44; // gpm_n_shader + gpm_n_mem;
    CreateBuffers();
    issued_list.clear();
    for (unsigned i = 0; i < 4; ++i) {
        unsigned m_total_nodes = (i == 0) ? n_shader / gpm_num :
                                 (i == 1) ? n_mem / gpm_num :
                                 connect_buffer_width;
        std::vector<bool> (m_issued)(m_total_nodes, false);
        issued_list.push_back(m_issued);
    }
    net.resize(n_subnets);
    net[0] = new xbar_router(0, static_cast<Interconnect_type>(0), m_n_shader,
                             m_n_mem, gpm_id, gpm_num, m_inct_config,
                             in_buffers_list[0],
                             out_buffers_list[1], out_buffers_list[3], out_buffers_list[2],
                             issued_list);
    net[1] = new xbar_router(1, static_cast<Interconnect_type>(1), m_n_shader,
                             m_n_mem, gpm_id, gpm_num, m_inct_config,
                             in_buffers_list[1],
                             out_buffers_list[0], out_buffers_list[3], out_buffers_list[2],
                             issued_list
                             );
    bypass_net.resize(2);
    bypass_net[0] = new xbar_bypass_router(2, static_cast<Interconnect_type>(2),
                             m_n_shader, m_n_mem, gpm_id, gpm_num,
                             m_inct_config, in_buffers_list[2],
                             out_buffers_list[0], out_buffers_list[1], out_buffers_list[3],
                             issued_list);
    bypass_net[1] = new xbar_bypass_router(3, static_cast<Interconnect_type>(2),
                             m_n_shader, m_n_mem, gpm_id, gpm_num,
                             m_inct_config, in_buffers_list[3],
                             out_buffers_list[0], out_buffers_list[1], out_buffers_list[2],
                             issued_list);
}

void LocalInterconnect::CreateBuffers() {
    in_buffers_list.clear();
    std::vector<std::queue<Packet>> in_buffers_0;
    in_buffers_0.resize(n_shader/gpm_num);
    in_buffers_list.push_back(in_buffers_0);
    std::vector<std::queue<Packet>> in_buffers_1;
    in_buffers_1.resize(n_mem/gpm_num);
    in_buffers_list.push_back(in_buffers_1);
    std::vector<std::queue<Packet>> in_buffers_2;
    in_buffers_2.resize(connect_buffer_width);
    in_buffers_list.push_back(in_buffers_2);
    std::vector<std::queue<Packet>> in_buffers_3;
    in_buffers_3.resize(connect_buffer_width);
    in_buffers_list.push_back(in_buffers_3);

    out_buffers_list.clear();
    std::vector<std::queue<Packet>> out_buffers_0;
    out_buffers_0.resize(n_shader/gpm_num);
    out_buffers_list.push_back(out_buffers_0);
    std::vector<std::queue<Packet>> out_buffers_1;
    out_buffers_1.resize(n_mem/gpm_num);
    out_buffers_list.push_back(out_buffers_1);
    std::vector<std::queue<Packet>> out_buffers_2;
    out_buffers_2.resize(connect_buffer_width);
    out_buffers_list.push_back(out_buffers_2);
    std::vector<std::queue<Packet>> out_buffers_3;
    out_buffers_3.resize(connect_buffer_width);
    out_buffers_list.push_back(out_buffers_3);
}

void LocalInterconnect::Init() {
    // empty
    // there is nothing to do
}

void LocalInterconnect::Push(unsigned input_deviceID, unsigned output_deviceID,
                             void* data, unsigned int size) {
    unsigned subnet;
    if (n_subnets == 1) {
        subnet = 0;
    } else {
        if (input_deviceID < n_shader) {
            subnet = 0;
        } else {
            subnet = 1;
        }
    }
    net[subnet]->Push(input_deviceID, output_deviceID, data, size);
}

void* LocalInterconnect::Pop(unsigned output_deviceID) {
    // 0-_n_shader-1 indicates reply(network 1), otherwise request(network 0)
    int subnet = 0;
    if (output_deviceID < n_shader) subnet = 1; //处理模式识别

    return net[subnet]->Pop(output_deviceID);
}

void LocalInterconnect::Advance() {
    for (auto& issued : issued_list) {
        unsigned len = issued.size();
        for (int i = 0; i < len; i++) {
            issued[i] = false;
        }
    }
    for (unsigned i = 0; i < n_subnets; ++i) {
        net[i]->Advance();
    }
    for (unsigned i = 0; i < 2; ++i) { // todo
        bypass_net[i]->Advance();
    }
}

bool LocalInterconnect::Busy() const { // todo 这个有没有用 ? 要是没用就不改了
    for (unsigned i = 0; i < n_subnets; ++i) {
        if (net[i]->Busy()) return true;
    }
    return false;
}

bool LocalInterconnect::HasBuffer(unsigned deviceID, unsigned int size) const {
    bool has_buffer = false;
    if ((n_subnets > 1) && deviceID >= n_shader)  // deviceID is memory node
        has_buffer = net[REPLY_NET]->Has_Buffer_In((deviceID-n_shader) % gpm_n_mem, 1); // size ?
    else
        has_buffer = net[REQ_NET]->Has_Buffer_In(deviceID % gpm_n_shader, 1); // size ?
    return has_buffer;
}

bool LocalInterconnect::in_buffers_list_full(int buffer_rank, int node_rank, int buffer_size) //判断是否已满,是返回true
{
    return in_buffers_list[buffer_rank][node_rank].size() >= buffer_size;
}
void LocalInterconnect::in_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt)
{
    in_buffers_list[buffer_rank][node_rank].push(cnt);
}
void LocalInterconnect::in_buffers_list_pop(int buffer_rank, int node_rank)
{
    return in_buffers_list[buffer_rank][node_rank].pop();
}

Packet LocalInterconnect::in_buffers_list_probe(int buffer_rank, int node_rank)
{
    return in_buffers_list[buffer_rank][node_rank].front();
}

bool LocalInterconnect::in_buffers_list_empty(int buffer_rank, int node_rank) //判断是否为空,空则返回true
{
    return in_buffers_list[buffer_rank][node_rank].empty();
}

bool LocalInterconnect::out_buffers_list_full(int buffer_rank, int node_rank, int buffer_size)
{
    return out_buffers_list[buffer_rank][node_rank].size() >= buffer_size;
}
void LocalInterconnect::out_buffers_list_push(int buffer_rank, int node_rank, const Packet& cnt)
{
    out_buffers_list[buffer_rank][node_rank].push(cnt);
}
void LocalInterconnect::out_buffers_list_pop(int buffer_rank, int node_rank)
{
    return out_buffers_list[buffer_rank][node_rank].pop();
}
Packet LocalInterconnect::out_buffers_list_probe(int buffer_rank, int node_rank)
{
    return out_buffers_list[buffer_rank][node_rank].front();
}
bool LocalInterconnect::out_buffers_list_empty(int buffer_rank, int node_rank)
{
    return out_buffers_list[buffer_rank][node_rank].empty();
}

void MCM_icnt::Push(unsigned int input_deviceID, unsigned int output_deviceID, void *data, unsigned int size) {
    //unsigned subnet;
    unsigned gpm_rank;
    if (input_deviceID < n_shader)
    {
        //subnet = 0;
        gpm_rank = (input_deviceID / (n_shader / gpm_num));
    } else {
        //subnet = 1;
        gpm_rank = ((input_deviceID - n_shader) / (n_mem / gpm_num));
    }
    m_icnts[gpm_rank]->Push(input_deviceID, output_deviceID, data, size);
}

void* MCM_icnt::Pop(unsigned int output_deviceID) {
    unsigned gpm_rank;
    if (output_deviceID < n_shader)
    {
        //subnet = 0;
        gpm_rank = (output_deviceID / (n_shader / gpm_num));
    } else {
        //subnet = 1;
        gpm_rank = ((output_deviceID - n_shader) / (n_mem / gpm_num));
    }
    return m_icnts[gpm_rank]->Pop(output_deviceID);
}

bool MCM_icnt::HasBuffer(unsigned int deviceID, unsigned int size) const {
    return m_icnts[get_gpm_num(deviceID)]->HasBuffer(deviceID, size); //是否还有剩余空间
//    return false;
}

int MCM_icnt::get_gpm_num (unsigned int output_deviceID) const {
    int gpm_n_shader = (n_shader / gpm_num);
    int gpm_n_mem = (n_mem / gpm_num);
    if (output_deviceID >= 0+gpm_n_shader*0 && output_deviceID < gpm_n_shader*0+gpm_n_shader ||
        output_deviceID >= n_shader+gpm_n_mem*0+0 && output_deviceID < n_shader+gpm_n_mem*0+gpm_n_mem) {
        return 0;
    }
    if (output_deviceID >= 0+gpm_n_shader*1 && output_deviceID < gpm_n_shader*1+gpm_n_shader ||
        output_deviceID >= n_shader+gpm_n_mem*1+0 && output_deviceID < n_shader+gpm_n_mem*1+gpm_n_mem) {
        return 1;
    } //模拟判断自己是哪个个GPM模块
    if (output_deviceID >= 0+gpm_n_shader*2 && output_deviceID < gpm_n_shader*2+gpm_n_shader ||
        output_deviceID >= n_shader+gpm_n_mem*2+0 && output_deviceID < n_shader+gpm_n_mem*2+gpm_n_mem) {
        return 2;
    }
    if (output_deviceID >= 0+gpm_n_shader*3 && output_deviceID < gpm_n_shader*3+gpm_n_shader ||
        output_deviceID >= n_shader+gpm_n_mem*3+0 && output_deviceID < n_shader+gpm_n_mem*3+gpm_n_mem) {
        return 3;
    }
}

void MCM_icnt::icnt_connect_cycle() {
    for (int i = 0; i < gpm_num; i++)
    {
        m_icnt_latency_queues[0][i]->crossbar_latency_queue_cycle(*m_icnts[i], *m_icnts[(i + 1) % gpm_num], 3, 2);
        m_icnt_latency_queues[1][i]->crossbar_latency_queue_cycle(*m_icnts[(i + 1) % gpm_num], *m_icnts[i], 2, 3); //in
        // out 互换,位置互换
        //0表示顺时针方向,
        // 1表示逆时针方向
    }
}

void MCM_icnt::icnt_cycle() {
    for (int i = 0; i < gpm_num; i++)
    {
        m_icnts[i]->Advance(); //先内部运算
    }
    icnt_connect_cycle();//再传输数据
}
