#include "BENSCHILLIBOWL.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

/* ============================================================
 * HELPER FUNCTIONS
 * ============================================================ */

/**
 * Checks if the restaurant's order queue is completely empty.
 * @param bcb Pointer to the restaurant struct.
 * @return true if the current size is 0, false otherwise.
 */
bool IsEmpty(BENSCHILLIBOWL* bcb) {
    return bcb->current_size == 0;
}

/**
 * Checks if the restaurant's order queue has reached its maximum capacity.
 * @param bcb Pointer to the restaurant struct.
 * @return true if the current size equals max_size, false otherwise.
 */
bool IsFull(BENSCHILLIBOWL* bcb) {
    return bcb->current_size == bcb->max_size;
}

/**
 * Appends a new order to the rear of the singly-linked list queue.
 * @param orders Pointer to the head of the order queue.
 * @param order Pointer to the new order being added.
 */
void AddOrderToBack(Order **orders, Order *order) {
    if (*orders == NULL) {
        *orders = order;
    } else {
        Order *current = *orders;
        while (current->next != NULL) {
            current = current->next;
        }
        current->next = order;
    }
}

/* ============================================================
 * CORE FUNCTIONS
 * ============================================================ */

/**
 * Selects a random item from the restaurant's predefined menu.
 * Utilizes an array of string pointers to ensure valid memory access.
 * @return A MenuItem (char pointer) representing the selected food.
 */
MenuItem PickRandomMenuItem() {
    const char* menu[] = {
        "Bens Chilli",
        "Bens Half-Smoke",
        "Bens Hot Dog",
        "Bens Chilli Cheese Fries",
        "Milkshake"
    };
    int num_items = 5;
    
    int choice = rand() % num_items;
    return (MenuItem)menu[choice];
}

/**
 * Allocates memory for the Restaurant and initializes all tracking variables,
 * the mutual exclusion lock (mutex), and the condition variables.
 * @param max_size The maximum number of orders the queue can hold at once.
 * @param expected_num_orders The total number of orders expected for the day.
 * @return A pointer to the newly allocated BENSCHILLIBOWL struct.
 */
BENSCHILLIBOWL* OpenRestaurant(int max_size, int expected_num_orders) {
    BENSCHILLIBOWL *bcb = (BENSCHILLIBOWL*) malloc(sizeof(BENSCHILLIBOWL));
    
    // Initialize standard restaurant variables
    bcb->orders = NULL;
    bcb->current_size = 0;
    bcb->max_size = max_size;
    bcb->next_order_number = 1;
    bcb->orders_handled = 0;
    bcb->expected_num_orders = expected_num_orders;
    
    // Initialize synchronization primitives
    pthread_mutex_init(&(bcb->mutex), NULL);
    pthread_cond_init(&(bcb->can_add_orders), NULL);
    pthread_cond_init(&(bcb->can_get_orders), NULL);
    
    printf("Restaurant is open!\n");
    return bcb;
}

/**
 * Safely closes the restaurant by verifying all orders were handled,
 * freeing any leftover orders in the queue (to prevent memory leaks),
 * destroying synchronization primitives, and freeing the restaurant struct.
 * @param bcb Pointer to the restaurant struct.
 */
void CloseRestaurant(BENSCHILLIBOWL* bcb) {
    // 1. Sanity check for unhandled orders
    if (bcb->orders_handled != bcb->expected_num_orders) {
        fprintf(stderr, "Error: Not all orders handled. Expected: %d, Handled: %d\n", 
                bcb->expected_num_orders, bcb->orders_handled);
    } else {
        printf("All %d orders were successfully handled.\n", bcb->orders_handled);
    }
    
    // 2. Memory Cleanup: Free any stranded orders left in the queue
    Order *current = bcb->orders;
    while (current != NULL) {
        Order *temp = current;
        current = current->next;
        free(temp);
    }
    
    // 3. Destroy synchronization primitives
    pthread_mutex_destroy(&(bcb->mutex));
    pthread_cond_destroy(&(bcb->can_add_orders));
    pthread_cond_destroy(&(bcb->can_get_orders));
    
    // 4. Free the core structure
    free(bcb);
    printf("Restaurant is closed!\n");
}

/**
 * Acts as the PRODUCER. Adds an order to the back of the queue.
 * If the queue is full, the thread will sleep until a cook frees up space.
 * @param bcb Pointer to the restaurant struct.
 * @param order Pointer to the order being added.
 * @return The assigned order number.
 */
int AddOrder(BENSCHILLIBOWL* bcb, Order* order) {
    pthread_mutex_lock(&(bcb->mutex));
    
    // Guard against spurious wakeups: Wait until there is space in the queue
    while (IsFull(bcb)) {
        pthread_cond_wait(&(bcb->can_add_orders), &(bcb->mutex));
    }
    
    // Assign order number and insert into the queue
    order->order_number = bcb->next_order_number++;
    AddOrderToBack(&(bcb->orders), order);
    bcb->current_size++;
    
    // Signal sleeping cooks that a new order is ready
    pthread_cond_signal(&(bcb->can_get_orders));
    
    pthread_mutex_unlock(&(bcb->mutex));
    
    return order->order_number;
}

/**
 * Acts as the CONSUMER. Removes an order from the front of the queue.
 * If the queue is empty, the thread will sleep until a customer places an order.
 * @param bcb Pointer to the restaurant struct.
 * @return A pointer to the retrieved order, or NULL if all orders are finished.
 */
Order *GetOrder(BENSCHILLIBOWL* bcb) {
    pthread_mutex_lock(&(bcb->mutex));
    
    // Guard against spurious wakeups: Wait until an order is available
    while (IsEmpty(bcb)) {
        // Exit condition: If all expected orders are done, cooks should go home
        if (bcb->orders_handled >= bcb->expected_num_orders) {
            pthread_mutex_unlock(&(bcb->mutex));
            return NULL;
        }
        pthread_cond_wait(&(bcb->can_get_orders), &(bcb->mutex));
    }
    
    // Retrieve the order from the front of the queue
    Order *order = bcb->orders;
    bcb->orders = bcb->orders->next;
    
    bcb->current_size--;
    bcb->orders_handled++;
    
    // Signal sleeping customers that there is now space in the queue
    pthread_cond_signal(&(bcb->can_add_orders));
    
    // Broadcast: If this was the final order, wake up all remaining cooks so they can exit safely
    if (bcb->orders_handled >= bcb->expected_num_orders) {
        pthread_cond_broadcast(&(bcb->can_get_orders));
    }
    
    pthread_mutex_unlock(&(bcb->mutex));
    
    return order;
}