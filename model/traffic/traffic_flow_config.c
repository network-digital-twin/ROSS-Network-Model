#include "network.h"

void read_csv(char *filename, flow_config_pe *config);

/***
 * Initialise global variable g_traffic_config_pe, which holds the configuration for traffic generation
 */

void init_traffic_config_pe() {
    printf("[DEBUG] node: %ld: init_traffic_config_pe() starts\n",g_tw_mynode);
    fflush(stdout);
    if(g_traffic_config_file_name[0] == '\0') { // traffic configuration file is not provided
        printf("[DEBUG] node: %ld: traffic configuration file is not provided; will generate traffic randomly later.\n",g_tw_mynode);
        printf("[DEBUG] node: %ld: init_traffic_config_pe() ends\n",g_tw_mynode);
        return;
    }
    g_traffic_config_pe = (flow_config_pe *)malloc(sizeof(flow_config_pe));
    g_traffic_config_pe->num_flows = 0;
    g_traffic_config_pe->flows = NULL;

    // 从文件中读取配置
    read_csv(g_traffic_config_file_name, g_traffic_config_pe);
    printf("[DEBUG] node: %ld: init_traffic_config_pe() ends\n",g_tw_mynode);
    fflush(stdout);
}

/**
 * Free the memory allocated for g_traffic_config_pe. Memory is safely handled even if it has not been initilised.
 * Can be invoked in switch_prerun() in network_switch.c after the traffic configuration is loaded by each LP (which happens in init_traffic_config_lp() in switch_init())
 */
void free_traffic_config_pe() {
    if(g_traffic_config_pe == NULL) {
        return;
    }
    printf("[DEBUG] node: %ld: free_traffic_config_pe() starts\n",g_tw_mynode);
    fflush(stdout);
    if(g_traffic_config_pe->flows != NULL) {
        free(g_traffic_config_pe->flows);
    }
    free(g_traffic_config_pe);
    g_traffic_config_pe = NULL;
    printf("[DEBUG] node: %ld: free_traffic_config_pe() ends\n",g_tw_mynode);
    fflush(stdout);
}


/***
 * Initialise traffic configuration for each LP
 * This is invoked in switch_init() in network_switch.c
 */
void init_traffic_config_lp(switch_state *s, tw_lp *lp) {
    printf("[DEBUG] node: %ld: LP: %ld: switch: %d: init_traffic_config_lp() starts\n",g_tw_mynode, lp->gid, s->conf->id);
    fflush(stdout);
    if(g_traffic_config_file_name[0] == '\0') { // traffic configuration file is not provided
        printf("[DEBUG] node: %ld: LP: %ld: switch: %d: init_traffic_config_lp() ends\n",g_tw_mynode, lp->gid, s->conf->id);
        fflush(stdout);
        return;
    }
    if(g_traffic_config_pe == NULL) {
        tw_error(TW_LOC, "Error: g_traffic_config_pe is not initialised.");
    }

    // Iterate through the flow configurations in g_traffic_config_pe
    // If the src_switch_id matches the current LP's switch id, add the flow to the LP's configuration
    // TODO: need to fix support for scenarios where no traffic configuration file is provided
    s->flow_config = (flow_config_lp *)malloc(sizeof(flow_config_lp));
    s->flow_config->num_flows = 0;
    s->flow_config->flows = NULL;
    for(int i = 0; i < g_traffic_config_pe->num_flows; i++) {
        if(g_traffic_config_pe->flows[i].src_switch_id == s->conf->id) {
            // Dynamically adjust the size of the flows array
            // TODO: this may be time consuming if the number of flows is large, because realloc() is run repeatedly for each flow
            if(s->flow_config->num_flows == 0) {
                s->flow_config->flows = (flow_lp *)malloc(sizeof(flow_lp));
            } else {
                s->flow_config->flows = realloc(s->flow_config->flows, (s->flow_config->num_flows + 1) * sizeof(flow_lp));
            }
            if(s->flow_config->flows == NULL) {
                tw_error(TW_LOC, "Error: Unable to allocate memory for flow configurations.");
            }

            // Copy the flow configuration to the LP's configuration
            flow_lp *this_flow = &s->flow_config->flows[s->flow_config->num_flows];
            this_flow->src_switch_id = g_traffic_config_pe->flows[i].src_switch_id;
            strcpy(this_flow->dest_ip, g_traffic_config_pe->flows[i].dest_ip);

            // Calculate the mean_wait_time for this flow
            int ret = 10; // default set to be an invalid value
            const port *port = get_port_for_next_hop(s->conf, this_flow->dest_ip, &ret); 
            if(ret == 0) {
                tw_error(TW_LOC, "Traffic Generation Error: The destination IP of the flow is the same as the port IP: node: %ld: LP: %ld: switch: %d: dest_ip: %s", g_tw_mynode, lp->gid, s->conf->id, this_flow->dest_ip);
            } 
            if(ret < 0) {
                tw_error(TW_LOC, "Traffic Generation Error: Unable to find port for next hop: node: %ld: LP: %ld: switch: %d: dest_ip: %s", g_tw_mynode, lp->gid, s->conf->id, this_flow->dest_ip);
            }
            this_flow->mean_wait_time = g_packet_size * 8 / (port->bw / 1000.0 / 1000.0 / 1000.0 * s->traffic_gen_load);
        
            if(this_flow->mean_wait_time <= 0) {
                tw_error(TW_LOC, "Traffic Generation Error: Invalid mean_wait_time: node: %ld: LP: %ld: switch: %d: dest_ip: %s: mean_wait_time: %d", g_tw_mynode, lp->gid, s->conf->id, this_flow->dest_ip, this_flow->mean_wait_time);
            }

            // Increment the number of flows
            s->flow_config->num_flows++;
        }
    }
    printf("[DEBUG] node: %ld: LP: %ld: switch: %d: init_traffic_config_lp() ends\n",g_tw_mynode, lp->gid, s->conf->id);
    fflush(stdout);
}



/***
 * This function reads a CSV file (FILENAME) and populates CONFIG.
 * In this function, the global variable g_tw_mynode is accessed.
 */
void read_csv(char *filename, flow_config_pe *config) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        tw_error(TW_LOC, "Error: Unable to open file :%s. Please check if --traffic-config-file is set properly", filename);
    }

    // 读取标题行
    char line[256];
    if (fgets(line, sizeof(line), file)) {
        // 解析标题行
        char *header_switch_id = strtok(line, ",");
        char *header_dest_switch_ip = strtok(NULL, ",");
        
        // 检查标题是否匹配预期格式
        if (header_switch_id == NULL || header_dest_switch_ip == NULL ||
            strcmp(header_switch_id, "src_switch_id") != 0 || strcmp(header_dest_switch_ip, "dest_switch_ip") != 0) {
            tw_error(TW_LOC, "Error: CSV header does not match expected format, we expect the header to be 'src_switch_id,dest_switch_ip'");
        }
    } else {
        tw_error(TW_LOC, "Error: Unable to read CSV header.");
    }

    // 初始化flows数组
    config->num_flows = 0;
    config->flows = NULL;
    size_t flows_capacity = 0;

    // 读取文件内容并处理
    while (fgets(line, sizeof(line), file)) {
        // 解析每行并添加到config中
        char *switch_id = strtok(line, ",");
        char *dest_switch_ip = strtok(NULL, ",");

        if (switch_id && dest_switch_ip) {
            // 判定该flow的src是否在当前PE上
            if (lp_to_pe[switch_id_to_lp_id(atoi(switch_id))] != g_tw_mynode) {
                continue;
            }

            // 动态调整flows数组的大小
            if (config->num_flows >= flows_capacity) {
                flows_capacity = flows_capacity == 0 ? 1 : flows_capacity * 2;
                config->flows = realloc(config->flows, flows_capacity * sizeof(flow_pe));
                if (config->flows == NULL) {
                    tw_error(TW_LOC, "Error: Unable to allocate memory for flows.");
                }
            }

            // 根据解析的值填充config
            config->flows[config->num_flows].src_switch_id = atoi(switch_id); 
            strncpy(config->flows[config->num_flows].dest_ip, dest_switch_ip, sizeof(config->flows[config->num_flows].dest_ip));
            config->num_flows++;
        }
    }

    fclose(file);
}