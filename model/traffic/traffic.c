#include "network.h"

int g_packet_size = 1400;


/***
 * Initialise global variable g_traffic_config_pe, which holds the configuration for traffic generation
 */

void init_traffic_config_pe_main() {
    printf("[DEBUG] node: %ld: init_traffic_config_pe_main() starts\n",g_tw_mynode);
    fflush(stdout);

    if(g_traffic_config_file_name[0] == '\0') { // traffic configuration file is not provided
        printf("[DEBUG] node: %ld: traffic configuration file is not provided; will generate traffic randomly later.\n",g_tw_mynode);
        g_traffic_config_flag = 0;
    } 
    else {
        g_traffic_config_flag = 1;
        init_traffic_config_1();
    }

    printf("[DEBUG] node: %ld: init_traffic_config_pe_main() ends\n",g_tw_mynode);
    fflush(stdout);
}

/**
 * Free the memory allocated for g_traffic_config_pe. Memory is safely handled even if it has not been initilised.
 * Can be invoked in switch_prerun() in network_switch.c after the traffic configuration is loaded by each LP (which happens in init_traffic_config_lp_main() in switch_init())
 */
void free_traffic_config_pe_main() {
    printf("[DEBUG] node: %ld: free_traffic_config_pe_main() starts\n",g_tw_mynode);
    fflush(stdout);

    if(g_traffic_config_flag == 0) {
        // Nothing to be done here
    } 
    else if(g_traffic_config_flag == 1) {
        free_traffic_config_pe_1();
    } 
    else if(g_traffic_config_flag < 0) {
        tw_error(TW_LOC, "Error: Traffic generation error; invalid value for g_traffic_config_flag: %d", g_traffic_config_flag);
    } 
    else {
        tw_error(TW_LOC, "Error: Traffic generation error; unknown value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }

    printf("[DEBUG] node: %ld: free_traffic_config_pe_main() ends\n",g_tw_mynode);
    fflush(stdout);
}


/**
 * Initialise traffic configuration for each LP
 * This is invoked in switch_init() in network_switch.c
 */
void init_traffic_config_lp_main(switch_state *s, tw_lp *lp) {
    printf("[DEBUG] node: %ld: LP: %ld: switch: %d: init_traffic_config_lp_main() starts\n",g_tw_mynode, lp->gid, s->conf->id);
    fflush(stdout);

    if(g_traffic_config_flag == 0) { // traffic configuration file is not provided
        // Nothing to be done here
    } 
    else if(g_traffic_config_flag == 1) {
        init_traffic_config_lp_1(s, lp);
    } 
    else if(g_traffic_config_flag < 0) {
        tw_error(TW_LOC, "Error: Traffic generation error; invalid value for g_traffic_config_flag: %d", g_traffic_config_flag);
    } 
    else {
        tw_error(TW_LOC, "Error: Traffic generation error; unknown value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }
    
    printf("[DEBUG] node: %ld: LP: %ld: switch: %d: init_traffic_config_lp_main() ends\n",g_tw_mynode, lp->gid, s->conf->id);
    fflush(stdout);
}


void kickoff_main(switch_state * s, tw_lp * lp) {
    if(g_traffic_config_flag == 0){
        // Randomly generate traffic
        kickoff_0(s, lp);
    } 
    else if(g_traffic_config_flag == 1) {
        // Generate traffic based on the configuration file
        kickoff_1(s, lp);
    } 
    else if(g_traffic_config_flag < 0) {
        tw_error(TW_LOC, "Error: Traffic generation error; invalid value for g_traffic_config_flag: %d", g_traffic_config_flag);
    } 
    else {
        tw_error(TW_LOC, "Error: Traffic generation error; unknown value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }
}

void handle_kickoff_event_main(switch_state * s, tw_bf * bf, tw_message * in_msg, tw_lp * lp) {
    if(g_traffic_config_flag == 0){
        // Randomly generate traffic
        handle_kickoff_event_0(s, bf, in_msg, lp);
    } 
    else if(g_traffic_config_flag == 1) {
        // Generate traffic based on the configuration file
        handle_kickoff_event_1(s, bf, in_msg, lp);
    } 
    else if(g_traffic_config_flag < 0) {
        tw_error(TW_LOC, "Error: Traffic generation error; invalid value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }
    else {
        tw_error(TW_LOC, "Error: Traffic generation error; unknown value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }
}

void handle_kickoff_event_main_rc(switch_state * s, tw_bf * bf, tw_message * in_msg, tw_lp * lp) {
    if(g_traffic_config_flag == 0){
        // Randomly generate traffic
        handle_kickoff_event_0_rc(s, bf, in_msg, lp);
    } 
    else if(g_traffic_config_flag == 1) {
        // Generate traffic based on the configuration file
        handle_kickoff_event_1_rc(s, bf, in_msg, lp);
    } 
    else if(g_traffic_config_flag < 0) {
        tw_error(TW_LOC, "Error: Traffic generation error; invalid value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }
    else {
        tw_error(TW_LOC, "Error: Traffic generation error; unknown value for g_traffic_config_flag: %d", g_traffic_config_flag);
    }
}

