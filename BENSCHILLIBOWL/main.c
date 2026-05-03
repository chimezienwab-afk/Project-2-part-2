#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include "BENSCHILLIBOWL.h"

// Adjust these based on how you want to test your implementation
#define BENSCHILLIBOWL_SIZE 100
#define NUM_CUSTOMERS 90
#define NUM_COOKS 10
#define ORDERS_PER_CUSTOMER 3
#define EXPECTED_NUM_ORDERS NUM_CUSTOMERS * ORDERS_PER_CUSTOMER

// Global variable for the restaurant
BENSCHILLIBOWL *bcb;

/* Thread function that represents a customer. */
void* BENSCHILLIBOWLCustomer(void* tid) {
    int customer_id = (int)(long) tid;
    
    for (int i = 0; i < ORDERS_PER_CUSTOMER; i++) {
        // Allocate space for order
        Order *order = (Order*) malloc(sizeof(Order));
        
        // Populate order
        order->menu_item = PickRandomMenuItem();
        order->customer_id = customer_id;
        order->next = NULL;
        
        // Add order to restaurant queue
        int order_number = AddOrder(bcb, order);
        printf("Customer #%d added order #%d\n", customer_id, order_number);
    }
    
    return NULL;
}

/* Thread function that represents a cook in the restaurant. */
void* BENSCHILLIBOWLCook(void* tid) {
    int cook_id = (int)(long) tid;
    int orders_fulfilled = 0;
    Order *order;
    
    // Get orders until GetOrder returns NULL (signaling all expected orders are done)
    while ((order = GetOrder(bcb)) != NULL) {
        printf("Cook #%d fulfilled order #%d for customer #%d\n", 
               cook_id, order->order_number, order->customer_id);
               
        // Free the memory allocated by the customer
        free(order);
        orders_fulfilled++;
    }
    
    printf("Cook #%d fulfilled %d orders\n", cook_id, orders_fulfilled);
    return NULL;
}

/* Runs when the program begins executing. */
int main() {
    pthread_t customers[NUM_CUSTOMERS];
    pthread_t cooks[NUM_COOKS];
    
    // Seed the random number generator
    srand(time(0));
    
    // Open the restaurant
    bcb = OpenRestaurant(BENSCHILLIBOWL_SIZE, EXPECTED_NUM_ORDERS);
    
    // Create Cook Threads
    for (int i = 0; i < NUM_COOKS; i++) {
        pthread_create(&cooks[i], NULL, BENSCHILLIBOWLCook, (void*)(long)(i + 1));
    }
    
    // Create Customer Threads
    for (int i = 0; i < NUM_CUSTOMERS; i++) {
        pthread_create(&customers[i], NULL, BENSCHILLIBOWLCustomer, (void*)(long)(i + 1));
    }
    
    // Wait for all Customers to finish placing their orders
    for (int i = 0; i < NUM_CUSTOMERS; i++) {
        pthread_join(customers[i], NULL);
    }
    
    // Wait for all Cooks to finish fulfilling the orders
    for (int i = 0; i < NUM_COOKS; i++) {
        pthread_join(cooks[i], NULL);
    }
    
    // Close the restaurant
    CloseRestaurant(bcb);
    
    return 0;
}