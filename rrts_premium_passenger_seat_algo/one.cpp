#include <iostream>
#include <vector>
#include <algorithms>

// A custom data structure that handles info about the particular seat the passenger is trying to book from
struct seat_name {
  int s_no;
  char to_stat;
  chat from_stat;
  bool state;
};

// A list of all the stations available to us at the line
vector<char> station_list = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J'};

bool trying_to_book(char curr_stat, char stat_to, seat_name arr[70]) {
  for (int i = 0; i < 70; i++) {
    if (arr[i].state == false) {
      return true;
    }
  }
  return false;
}


int main() {

  seat_name metro_train1[70];

    



  return 0;
}

