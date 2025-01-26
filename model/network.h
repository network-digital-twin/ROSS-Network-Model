#ifndef _network_h
#define _network_h

#include "ross.h"
#include "util/parse_new_config.h"

#define NUM_QOS_LEVEL 3

#define MAX(i, j) (((i) > (j)) ? (i) : (j))
#define MAX_RECORDS 10000 // 10000 records to store statistics in a switch
#define TIME_TO_LIVE 64

// ===================================
// Traffic flow config stored on a PE (Physical Process)
// ===================================

typedef struct flow_pe {
    int src_switch_id;
    int src_lp_id;
    char dest_ip[16];
    // Can add more here in the future
} flow_pe;

typedef struct flow_config_pe {
    long num_flows;
    struct flow_pe *flows;
} flow_config_pe;


// ===================================
// Traffic flow config stored on an LP (Logical Process)
// ===================================

typedef struct flow_lp {
    int src_switch_id;
    char dest_ip[16];
    int mean_wait_time;  // in nanoseconds; mean inter-arrival time of two consecutive packets
    // Can add more here in the future
} flow_lp;

typedef struct flow_config_lp {
    long num_flows;
    struct flow_lp *flows;
} flow_config_lp;


// ===================================
// PACKET STRUCTS --------------------
// ===================================

typedef struct {
    unsigned long long pid;  // packet ID
    tw_stime send_time; // Initial time when the packet is generated
    tw_lpid src; // Source switch LP ID
    tw_lpid src_switch; // Source switch ID
    tw_lpid dest; // Final destination switch LP ID
    char destIP[16]; // Final destination switch IP
    tw_lpid prev_hop; // LP ID of the previous hop switch
    tw_lpid next_hop; // LP ID of the next hop switch
    int size_in_bytes;
    int type;  // ToS (type of service)
    int TTL; 
} packet;

// ===================================
// QOS REVERSE COMPUTATION STRUCTS ---
// ===================================
// Used for storing snapshot of the QoS modules.

// QOS METER STATE -------------------
typedef struct {
    uint32_t T_c;
    uint32_t T_e;
    tw_stime last_update_time;
} srTCM_state;

// QOS SCHEDULER STATE -------------------
typedef struct {
    int last_priority;
    packet packet;
} sp_scheduler_state;

// QOS SHAPER STATE -------------------
typedef struct {
    long long tokens;
    tw_stime last_update_time;
} token_bucket_state;

// QOS DROPPER STATE -------------------
typedef struct {
    double avg;
    tw_stime q_time;
} REDdropper_state;

// QOS FULL STATE ---------------------
typedef struct {
    int meter_index;
    int shaper_index;
    srTCM_state meter_state;
    sp_scheduler_state scheduler_state;
    token_bucket_state shaper_state;
    REDdropper_state dropper_state;
    double dropper_q_time;  // an extra field to record another q_time // TODO: this is not elegant!
    tw_stime port_available_time_rc; // For reverse computation: the next available time of a port
} qos_state_rc; // snapshot of full state of QoS modules that are useful for reverse computation


// This struct defines the statistics of a flow
typedef struct {
    int src_switch_id;
    double avg_delay;  // average delay in ns
    double jitter;  // jitter in ns
    int count;  // number of received packets
    double completed_avg_hops;  // average hops of the completed packets of this flow
    // int drop_count;  // number of dropped packets
    // double drop_avg_hops;  // average hops of the dropped packets of this flow
} flow_stat;

extern void print_flow_stat(flow_stat *f);

typedef struct {
    unsigned long long drop_count;  // the packet dropped in this switch
    unsigned long long rcvd_final_dst_count;   // the packet whose final dest is this switch
    unsigned long long forward_count;  // the packet forwarded by this switch
    unsigned long long rcvd_count; // the packet received by this switch whose final dest is not this switch
    unsigned long long gen_count;  // the packet generated from this switch
    int num_flows; // number of entries of flow_stat *data_array
    flow_stat *data_array;  
} model_sample;

// ===================================
// MESSAGE STRUCTS --------------------
// ===================================

typedef enum {
    KICKOFF,
    ARRIVE,
    SEND,
} message_type;

// It should not contain any pointers, otherwise the operations with qos queues will be affected.
// In distributed mode, having pointers may also cause problem.
typedef struct
{
    message_type type;
    int port_id;   // for SEND event and reverse computations: which output port to use
    int flow_index; // for KICKOFF event: which flow to generate
    packet packet;
    qos_state_rc qos_state_snapshot; // Snapshot of QoS modules. Used for reverse computation
    flow_stat flow_stat_snapshot; // Snapshot of the statistics of a flow. Used for reverse computation
} tw_message;


// ===================================
// QOS STRUCTS -----------------------
// ===================================

// QOS QUEUE STRUCTS -----------------------------
typedef struct node_t {
    packet data;
    struct node_t *next;
    struct node_t *prev;
} node_t;

typedef struct {
    int num_packets;
    int size_in_bytes;  // total size of all packets
    int max_size_in_bytes;  // capacity of the queue
    node_t *head;
    node_t *tail;
} queue_t;

// QOS SHAPER STRUCTS -----------------------------
typedef struct token_bucket {
    long long capacity; // in bits
    long long tokens; // Current number of tokens. 1 token == 1 bit
    double rate; // unit: tokens per nanosecond (Giga tokens per second)
    double port_bandwidth;  // Gbps. The bandwidth of the port that the bucket is attached to.
    tw_stime last_update_time;
} token_bucket;

typedef struct REDdropper {
    double minth;  // minimum threshold
    double maxth;  // maximum threshold
    double maxp;  // maximum probability
    double wq;  // weights for calculating average queue length
    double avg;  // average queue length
    double q_time; // in ns
    queue_t *queue;  // pointer to the queue that the dropper is attached to
} REDdropper;

// QOS SCHEDULER STRUCTS -----------------------------
typedef struct {
    int num_queues;  // number of QoS queues (size of queue_list)
    int last_priority;  // For reverse computation only; last priority that has been served
    queue_t *queue_list;  // pointer to existing list of queues, index of the queue indicates the priority. 0 is the highest priority.
    token_bucket *shaper;  // pointer to the shaper
} sp_scheduler;

// QOS METER STRUCTS -----------------------------

enum {
    COLOR_GREEN = 0,
    COLOR_YELLOW = 1,
    COLOR_RED = 2
};

typedef struct {
    double CIR;  // (Unit: Mbps == bits per micro-sec) committed information rate: token generation rate;
    uint32_t CBS;  // (in bits) committed burst size: capacity of bucket C;
    uint32_t EBS;  // (in bits) excess burst size: capacity of bucket E; can be 0;
    int is_color_aware;  // 1 for color-aware mode, 0 for color-blind mode
} params_srTCM;

typedef struct {
    uint32_t T_c;  // number of tokens in bucket C, initialised to CBS
    uint32_t T_e;  // number of tokens in bucket E, initialised to EBS
    tw_stime last_update_time;  // last time the meter is updated
    params_srTCM params;
} srTCM;



// ===================================
// FUNCTIONS -------------------------
// ===================================

// QOS QUEUE FUNCTIONS -----------------------------

void queue_init(queue_t *queue, int capacity_in_bytes);
void queue_destroy(queue_t *queue);
node_t * queue_put(queue_t *queue, const tw_message *msg);
void queue_put_reverse(queue_t *queue);
node_t *queue_take(queue_t *queue);
void queue_take_reverse(queue_t *queue, const packet *pkt);


// QOS SHAPER FUNCTIONS -----------------------------

void token_bucket_init(token_bucket *bucket, uint32_t capacity, double rate, double port_bandwidth);
void token_bucket_consume(token_bucket *bucket, const packet *pkt, tw_stime current_time);
void token_bucket_consume_reverse(token_bucket *bucket, token_bucket_state *bucket_state);
void token_bucket_snapshot(token_bucket *bucket, token_bucket_state *state);
tw_stime token_bucket_next_available_time(token_bucket *bucket, int packet_size);
int token_bucket_ready(token_bucket *shaper, int packet_size);

// QOS SCHEDULER FUNCTIONS -----------------------------

void sp_init(sp_scheduler *scheduler, queue_t *queue_list, int num_queues, token_bucket *shaper);
node_t *sp_update(sp_scheduler* scheduler);
void sp_update_reverse(sp_scheduler* scheduler, const sp_scheduler_state *state);
int sp_has_next(const sp_scheduler *scheduler);
void sp_delta(sp_scheduler *scheduler, const packet *dequeued_pkt, sp_scheduler_state *state);

// QOS METER FUNCTIONS -----------------------------

void srTCM_init(srTCM *meter, const params_srTCM *params);
int srTCM_update(srTCM *meter, const tw_message *msg, tw_stime current_time);
void srTCM_update_reverse(srTCM *meter, const srTCM_state *meter_state);
void srTCM_snapshot(const srTCM *meter, srTCM_state* state);

// QOS DROPPER FUNCTIONS -----------------------------
void REDdropper_init(REDdropper *dropper, double minth, double maxth, double maxp, double wq, queue_t* queue);
int REDdropper_update(REDdropper *dropper, tw_stime current_time);
void REDdropper_snapshot(REDdropper *dropper, REDdropper_state *state);
void REDdropper_update_reverse(REDdropper *dropper, REDdropper_state *state);
void REDdropper_time_update(REDdropper *dropper, tw_stime current_time);

// ===================================
// LP
// ===================================

//LP STATE STRUCTS -----------------------------

typedef struct {
     int num_packets_sent;
     int num_packets_recvd;
} terminal_state;

typedef struct {
    unsigned long pid;  // packet ID
    double delay; // delay of this packet in ns
    unsigned char drop;  // 1 for dropped, 0 for not dropped
} record;

typedef struct {
    unsigned long long num_packets_dropped;  // the packet dropped in this switch
    unsigned long long num_packets_dropped_TTL;  
    unsigned long long num_packets_dropped_route; // the packet dropped due to routing table
    unsigned long long num_packets_sent;  // the packet sent from this switch
    unsigned long long received; // the packet received by this switch whose final dest is not this switch
    unsigned long long num_packets_recvd; // the packet whose final dest is this switch
    unsigned long long num_packets_gen;  // the packet generated from this switch
    record *records;
    unsigned long long records_capacity; // the max number of record the `records` can contain.
    unsigned long long events;
    flow_stat **flows;
    unsigned int num_flows; // number of entries of flow_stat **flows
    int *flow_keys; // existing keys of flow_stat **flows where there is a valid entry.
} stats;  // stats of the switch

typedef struct {
    unsigned long long num_packets_sent;
    unsigned long long num_packets_recvd;
} port_stats;

typedef struct {
    int num_qos_levels;
    int num_queues;
    queue_t *qos_queue_list;
    int num_meters;
    srTCM *meter_list;
    int num_schedulers;
    sp_scheduler *scheduler_list;
    int num_shapers;
    token_bucket *shaper_list;
    REDdropper *dropper_list;
    // Ports
    int num_ports;  // number of ports that connect to switches (not to terminals)
    int *port_flags;
    double *bandwidths;  // the bandwidth of each to-switch port (Gbps)
    tw_stime *ports_available_time; // the next available time of each port (due to busy with packet injection)
    tw_stime *propagation_delays;  // the propagation delay of each out port's physical cable
    // Routing table
    route *routing;  // Routing table. The index is the final destination switch's GID/LID
    int routing_table_size; // number of records in the routing table

    config *conf;
    // char *dest_ip; // the destination IP of the packet generated by this switch
    double traffic_gen_load; // the load of the generated traffic, percentage of the output port bandwidth
    // int mean_wait_time; // in nanosecond, this is the mean inter-arrival time of two packets (100Gbps; 1400B per packet)
    flow_config_lp *flow_config;  // the traffic flow configuration of this switch
    stats *stats;
    port_stats *port_stats;
} switch_state;


//MAPPING -----------------------------
enum lpTypeVals
{
     TERMINAL = 0,
     SWITCH = 1
};
extern tw_lpid lpTypeMapper(tw_lpid gid);
extern tw_peid network_map(tw_lpid gid);
extern tw_peid custom_mapping_lp_to_pe(tw_lpid gid);
extern void custom_mapping_setup();
extern tw_lp *custom_mapping_lpgid_to_local(tw_lpid gid);
extern void init_partition(char *filename, tw_lpid total_lps);
extern void init_switch_to_lp(char *filename);
extern tw_lpid *switch_to_lp; // the mapping from switch ID to LP ID
extern tw_lpid switch_id_to_lp_id(tw_lpid switch_id);
extern tw_lpid lp_id_to_switch_id(tw_lpid lpid);


// UTILS FUNCTIONS -------------------------------
tw_stime calc_injection_delay(int bytes, double Gbps);
extern void print_message(const tw_message *msg);
extern void print_switch_stats(const switch_state *s, tw_lp *lp);
extern void switch_init_stats(switch_state *s, tw_lp *lp);
extern void switch_free_stats(switch_state *s);
extern void write_switch_stats_to_file(const switch_state *s, tw_lp *lp);
extern void switch_update_stats(stats *st, unsigned long pid, double delay, unsigned char drop);
extern void switch_update_stats_reverse(stats *st, unsigned char drop);

extern void switch_update_flow_stats(stats *st, tw_message *msg, tw_lp *lp);
extern void switch_update_flow_stats_RC(stats *st, const tw_message *msg, tw_lp *lp);
extern void merge_files(const char *dir_path, const char *merged_filename, const char *header);
//DRIVER -----------------------------

extern void terminal_init(terminal_state *s, tw_lp *lp);
extern void terminal_prerun(terminal_state *s, tw_lp *lp);
extern void terminal_final(terminal_state *s, tw_lp *lp);
extern void terminal_commit(terminal_state *s, tw_bf *bf, tw_message *m, tw_lp *lp);


extern void switch_init(switch_state *s, tw_lp *lp);
extern void switch_prerun(switch_state *s, tw_lp *lp);
extern void switch_event_handler(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);
extern void switch_RC_event_handler(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);
extern void switch_final(switch_state *s, tw_lp *lp);
extern void switch_commit(switch_state *s, tw_bf *bf, tw_message *m, tw_lp *lp);

// For traffic flow generation
extern void init_traffic_config_pe_main();
extern void free_traffic_config_pe_main();
extern void init_traffic_config_lp_main(switch_state *s, tw_lp *lp);
extern void kickoff_main(switch_state *s, tw_lp *lp);
extern void handle_kickoff_event_main(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);
extern void handle_kickoff_event_main_rc(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);

extern void kickoff_0(switch_state *s, tw_lp *lp);
extern void handle_kickoff_event_0(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);
extern void handle_kickoff_event_0_rc(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);

extern void init_traffic_config_1();
extern void free_traffic_config_pe_1();
extern void init_traffic_config_lp_1(switch_state *s, tw_lp *lp);
extern void kickoff_1(switch_state *s, tw_lp *lp);
extern void handle_kickoff_event_1(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);
extern void handle_kickoff_event_1_rc(switch_state *s, tw_bf *bf, tw_message *in_msg, tw_lp *lp);

extern char g_event_stat_flag;
extern char * g_traffic_config_file_name;
extern char g_traffic_config_flag; // 0 for random traffic generation, 1 for traffic generation from a file
extern flow_config_pe *g_traffic_config_pe; // store traffic configs for LPs on this PE, will be freed after the simulation is fully initialised

// extern void event_trace(tw_message *m, tw_lp *lp, char *buffer, int *collect_flag);
extern void event_trace(tw_message *m, tw_lp *lp, char *buffer, int *collect_flag);
extern void sample_event_collect(switch_state *s, tw_bf *b, tw_lp *analysis_lp, model_sample *sample_buffer);
extern void sample_event_collect_RC(switch_state *s, tw_bf *b, tw_lp *analysis_lp, model_sample *sample_buffer);
extern void stats_collect(switch_state *s, tw_lp *lp, char *buffer);


//MAIN -----------------------------

extern tw_lptype model_lps[];

tw_stime lookahead;
unsigned int nlp_per_pe;
unsigned int num_LPs_per_pe;

tw_lpid total_terminals;
tw_lpid total_switches;
extern char *trace_path;
extern char *route_dir_path;
extern char *home_dir; //used for output directory
extern char *out_dir; //output dir
extern char *stat_out_dir; //output dir for statistics
extern char *stat_out_file_name;

extern int queue_capacity_0; // in bytes
extern int queue_capacity_1; // in bytes
extern int queue_capacity_2; // in bytes

extern uint32_t srTCM_CBS;
extern uint32_t srTCM_EBS;

extern double traffic_gen_load; // the load of the generated traffic, percentage of the output port bandwidth
extern tw_stime propagation_delay; // in nanosecond: switch-to-switch propagation delay
extern char *partition_file;
extern tw_peid *pe_to_num_lps;
extern tw_lpid *lp_to_pe;
extern tw_lpid *lp_to_lid;
extern tw_lpid *local_gids; // the list of GIDs on this particular PE.

extern char g_port_stat_flag; // used to identify whether to collect port statistics
extern char g_event_stat_flag; // used to identify whether to collect event statistics
FILE * node_out_file;

extern int g_packet_size;  // defined in traffic_generation.c

extern unsigned int g_max_num_sampled_flows;
#endif
