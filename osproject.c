#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <semaphore.h>

#define CAR_COUNT 30
#define TOLL_BOOTH_COUNT 4
#define FERRY_CAPACITY 20

typedef enum { CAR, MINIBUS, TRUCK } VehicleType;
typedef enum { LEFT, RIGHT } Bank;

const char *vehicle_str[] = {"Car", "Minibus", "Truck"};
const char *bank_str[] = {"Left", "Right"};
const char *toll_booth_str[] = {"Toll-1", "Toll-2", "Toll-3", "Toll-4"};

typedef struct {
    int id;
    VehicleType type;
    int weight;
    Bank bank;
    Bank starting_bank;
    int crossed_count;
    int waiting_in_square; // 0: Newly arrived/departed, 1: Waiting in square (passed toll booth)
} Vehicle;

// SEMAPHORES
sem_t toll_booth_semaphore[TOLL_BOOTH_COUNT];

pthread_mutex_t ferry_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t square_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t square_cond = PTHREAD_COND_INITIALIZER;
pthread_cond_t ferry_departure_ready_cond = PTHREAD_COND_INITIALIZER; // Notifies that the ferry is ready for departure

int vehicles_in_square = 0;
int vehicles_on_active_bank = 0;
int square_ready = 0;

int ferry_departure_signal_given = 0; // Controls the ferry's departure signal

int ferry_max_capacity = FERRY_CAPACITY;
int ferry_current_weight = 0;
int ferry_vehicle_count = 0;
Vehicle *ferry_vehicles[CAR_COUNT];
int ferry_vehicles_count = 0;

pthread_t vehicle_tid[CAR_COUNT];

int calculate_toll_booth_number(Bank bank) {
    return (bank == LEFT) ? rand() % 2 : 2 + rand() % 2;
}

void depart_ferry(Bank *active_bank) {
    printf("\n=== Ferry departing from %s bank ===\n", bank_str[*active_bank]);
    usleep(500);
    *active_bank = (*active_bank == LEFT) ? RIGHT : LEFT;
    printf("=== Ferry arrived at %s bank ===\n", bank_str[*active_bank]);

    for (int i = 0; i < ferry_vehicles_count; i++) {
        Vehicle *vehicle = ferry_vehicles[i];
        printf("[%s-%d] Departed from ferry\n", vehicle_str[vehicle->type], vehicle->id);
        vehicle->bank = *active_bank;
        vehicle->crossed_count++;
        vehicle->waiting_in_square = 0; // Vehicle disembarked from ferry, no longer waiting in the square, ready for a new round.
    }

    ferry_current_weight = 0;
    ferry_vehicle_count = 0;
    ferry_vehicles_count = 0;
    ferry_departure_signal_given = 0; // Ferry is at a new bank, reset departure signal
}

void *vehicle_thread(void *arg) {
    Vehicle *vehicle = (Vehicle *)arg;
    int toll_booth_index;

    // If the vehicle is not yet waiting in the square (i.e., it's arriving for the first time in this round), pass it through a toll booth.
    if (vehicle->waiting_in_square == 0) {
        toll_booth_index = calculate_toll_booth_number(vehicle->bank);
        sem_wait(&toll_booth_semaphore[toll_booth_index]);
        printf("[%s-%d] %s bank - Passing through %s\n", vehicle_str[vehicle->type], vehicle->id, bank_str[vehicle->bank], toll_booth_str[toll_booth_index]);
        usleep(500);
        sem_post(&toll_booth_semaphore[toll_booth_index]);
        vehicle->waiting_in_square = 1; // After passing the toll booth, it starts waiting in the square
    } else {
        printf("[%s-%d] Still waiting in the square\n", vehicle_str[vehicle->type], vehicle->id);
    }

    // Enter the square
    pthread_mutex_lock(&square_mutex);
    vehicles_in_square++;

    printf("[%s-%d] Waiting in square... \n",
           vehicle_str[vehicle->type], vehicle->id); // Removed %d/%d from printf as it's not consistent in original
                                                      // vehicles_in_square, vehicles_on_active_bank);

    if (vehicles_in_square == vehicles_on_active_bank) {
        square_ready = 1;
        pthread_cond_broadcast(&square_cond); // All vehicles gathered in the square
    } else {
        while (!square_ready) {
            pthread_cond_wait(&square_cond, &square_mutex);
        }
    }
    pthread_mutex_unlock(&square_mutex);

    // Ferry boarding part
    pthread_mutex_lock(&ferry_mutex);

    // If ferry departure signal not given AND vehicle is still waiting in the square
    if (!ferry_departure_signal_given && vehicle->waiting_in_square) {
        if (ferry_current_weight + vehicle->weight <= ferry_max_capacity) {
            ferry_current_weight += vehicle->weight;
            ferry_vehicle_count++;
            ferry_vehicles[ferry_vehicles_count++] = vehicle;
            printf("[%s-%d] Boarded ferry. Total weight: %d units (%d vehicles)\n",
                   vehicle_str[vehicle->type], vehicle->id, ferry_current_weight, ferry_vehicle_count);
            vehicle->waiting_in_square = 0; // No longer waiting in the square as it boarded the ferry

            // If this vehicle filled the ferry, give departure signal.
            if (ferry_current_weight == ferry_max_capacity) {
                ferry_departure_signal_given = 1;
                pthread_cond_broadcast(&ferry_departure_ready_cond); // Notify other vehicles and main thread
                printf("\n--- Ferry capacity full, departure signal given! ---\n");
            }
        } else {
            // Does not fit on the ferry
            printf("[%s-%d] Does not fit on the ferry, continues to wait in the square.\n", vehicle_str[vehicle->type], vehicle->id);
            // Since this is the first vehicle that doesn't fit, signal that the ferry should depart with current vehicles.
            ferry_departure_signal_given = 1;
            pthread_cond_broadcast(&ferry_departure_ready_cond); // Notify other vehicles and main thread
            printf("\n--- Vehicle that doesn't fit on the ferry detected, ferry departure signal given with current vehicles! ---\n");
        }
    }        pthread_mutex_unlock(&ferry_mutex);

    return NULL;
}

int returned_to_starting_state(Vehicle vehicles[]) {
    for (int i = 0; i < CAR_COUNT; i++) {
        if (!(vehicles[i].crossed_count == 2 && vehicles[i].bank == vehicles[i].starting_bank)) {
            return 0;
        }
    }
    return 1;
}

int main() {
    srand(time(NULL));

    for (int i = 0; i < TOLL_BOOTH_COUNT; i++) {
        sem_init(&toll_booth_semaphore[i], 0, 1); // each toll booth takes 1 vehicle at a time
    }

    Vehicle vehicles[CAR_COUNT];

    // Create vehicles (12 cars, 10 minibuses, 8 trucks)
    for (int i = 0; i < CAR_COUNT; i++) {
        vehicles[i].id = i + 1;
        if (i < 12) { // First 12 vehicles are cars
            vehicles[i].type = CAR;
            vehicles[i].weight = 1;
        } else if (i < 22) { // Next 10 vehicles are minibuses (12-21)
            vehicles[i].type = MINIBUS;
            vehicles[i].weight = 2;
        } else { // Remaining 8 vehicles are trucks (22-29)
            vehicles[i].type = TRUCK;
            vehicles[i].weight = 3;
        }
        vehicles[i].bank = rand() % 2;
        vehicles[i].starting_bank = vehicles[i].bank;
        vehicles[i].crossed_count = 0;
        vehicles[i].waiting_in_square = 0; // Initially none are waiting in the square
    }
    printf("=== Starting banks for all vehicles ===\n");
    for (int i = 0; i < CAR_COUNT; i++) {
        printf("[%s-%d] Starting bank: %s\n", vehicle_str[vehicles[i].type], vehicles[i].id, bank_str[vehicles[i].bank]);
    }
    printf("========================================\n");

    // Bank active_bank = LEFT;
    Bank active_bank = rand() % 2; // 0: LEFT, 1: RIGHT
    printf("=== Ferry will depart from %s bank first ===\n", bank_str[active_bank]);


    while (1) {
        printf("\n=== Ferry is at %s Bank. Vehicles on Active Bank are Being Processed ===\n", bank_str[active_bank]);

        vehicles_in_square = 0;
        square_ready = 0;
        vehicles_on_active_bank = 0;
        ferry_departure_signal_given = 0; // Reset departure signal at the beginning of each round

        // Count vehicles on the active bank (newly arrived + those waiting in the square)
        for (int i = 0; i < CAR_COUNT; i++) {
            if (vehicles[i].bank == active_bank &&
                (vehicles[i].crossed_count == 0 || (vehicles[i].crossed_count == 1 && vehicles[i].bank != vehicles[i].starting_bank) || vehicles[i].waiting_in_square)) {
                vehicles_on_active_bank++;
            }
        }
        if (vehicles_on_active_bank == 0) {
            printf("No vehicles to board the ferry on the active bank. Ferry departing empty.\n");
            depart_ferry(&active_bank);
            if (returned_to_starting_state(vehicles)) {
                printf("\n=== All vehicles returned to their original banks. Simulation ending ===\n");
                break;
            }
            continue; // Proceed to the next loop iteration
        }

        // Create and run vehicle threads
        for (int i = 0; i < CAR_COUNT; i++) {
            if (vehicles[i].bank == active_bank &&
                (vehicles[i].crossed_count == 0 || (vehicles[i].crossed_count == 1 && vehicles[i].bank != vehicles[i].starting_bank) || vehicles[i].waiting_in_square)) {
                pthread_create(&vehicle_tid[i], NULL, vehicle_thread, &vehicles[i]);
            }
        }

        // Wait for all vehicle threads to gather in the square (or pass the toll booth)
        for (int i = 0; i < CAR_COUNT; i++) {
            if (vehicles[i].bank == active_bank &&
                (vehicles[i].crossed_count == 0 || (vehicles[i].crossed_count == 1 && vehicles[i].bank != vehicles[i].starting_bank) || vehicles[i].waiting_in_square)) {
                pthread_join(vehicle_tid[i], NULL);
            }
        }

        pthread_mutex_lock(&ferry_mutex);
        // After all vehicles have attempted to board, check if the ferry is ready for departure
        if (!ferry_departure_signal_given && ferry_current_weight > 0) {
            // This situation means all vehicles attempted to board but no one filled the capacity
            // or no one fit, but the ferry still has some load.
            printf("\n--- Ferry not completely full, but all available vehicles attempted. Ferry departing with current load. ---\n");
            ferry_departure_signal_given = 1;
        } else if (!ferry_departure_signal_given && ferry_current_weight == 0) {
             // No vehicles could board, ferry departs empty
            printf("\n--- No vehicles could board the ferry, departing empty from %s bank. ---\n", bank_str[active_bank]);
            ferry_departure_signal_given = 1;
        }

        // If ferry_departure_signal_given flag is set, depart the ferry
        if (ferry_departure_signal_given) {
             pthread_cond_broadcast(&ferry_departure_ready_cond); // Signal other waiting vehicles
             depart_ferry(&active_bank);
        }
        pthread_mutex_unlock(&ferry_mutex);


        // Check if simulation should end
        if (returned_to_starting_state(vehicles)) {
            printf("\n=== All vehicles returned to their original banks. Simulation ending ===\n");
            break;
        }
    }

    for (int i = 0; i < TOLL_BOOTH_COUNT; i++) {
        sem_destroy(&toll_booth_semaphore[i]);
    }

    pthread_mutex_destroy(&square_mutex);
    pthread_cond_destroy(&square_cond);
    pthread_cond_destroy(&ferry_departure_ready_cond);

    return 0;
}

