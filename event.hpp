#pragma once

#include <cstdlib>
#include <sstream>
#include <time.h>

class Event {
  std::string _raw;

  std::string property(std::string component, std::string property) {
    std::stringstream raw_stream(_raw);
    std::string line;
    bool in_component = false;
    while (getline(raw_stream, line, '\n')) {
      while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
        line.pop_back();  // remove trailing \r & \n
      }
      if (line.find("BEGIN:" + component) != std::string::npos) { in_component = true; }
      if (line.find("END:" + component) != std::string::npos) { break; }
      if (in_component && line.find(property) != std::string::npos) {
        size_t colon_pos = line.find(':');
        if (colon_pos != std::string::npos) {
          std::string prop_name = line.substr(0, colon_pos);
          if (prop_name == property || prop_name.rfind(property + ";", 0) == 0) {
            return line.substr(colon_pos + 1);
          }
        }
      }
    }
    return "";
  }

  tm to_time_info(std::string datetime) {  // rfc5545 datetime
    tm time_info = { 0 };
    if (datetime.length() < 8) { return time_info; }
    time_info.tm_year = std::atoi(datetime.substr(0, 4).c_str()) - 1900;
    time_info.tm_mon = std::atoi(datetime.substr(4, 2).c_str()) - 1;
    time_info.tm_mday = std::atoi(datetime.substr(6, 2).c_str());
    size_t t_pos = datetime.find('T');
    if (t_pos != std::string::npos && datetime.length() >= t_pos + 7) {
      time_info.tm_hour = std::atoi(datetime.substr(t_pos + 1, 2).c_str());
      time_info.tm_min = std::atoi(datetime.substr(t_pos + 3, 2).c_str());
      time_info.tm_sec = std::atoi(datetime.substr(t_pos + 5, 2).c_str());
    }
    time_info.tm_isdst = -1;

    if (!datetime.empty() && datetime.back() == 'Z') {
      char* old_tz = getenv("TZ");
      setenv("TZ", "UTC0", 1);
      tzset();
      time_t timestamp = mktime(&time_info);
      if (old_tz) {
        setenv("TZ", old_tz, 1);
      } else {
        unsetenv("TZ");
      }
      tzset();
      return *localtime(&timestamp);
    } else {
      mktime(&time_info);
      return time_info;
    }
  }

public:
  Event(std::string raw) {
    _raw = raw;
  }

  std::string summary() {
    return property("VEVENT", "SUMMARY");
  }

  tm start() {
    std::string attr = property("VEVENT", "DTSTART;VALUE=DATE");
    if (attr.empty()) { attr = property("VEVENT", "DTSTART"); }
    return to_time_info(attr);
  }

  std::string formatted_start(std::string fmt) {
    tm time_info = start();
    char formatted[100];
    strftime(formatted, sizeof(formatted), fmt.c_str(), &time_info);
    std::string str = formatted;
    return str;
  }

  std::string duration() {
    return property("VEVENT", "DURATION");
  }

  bool starts_on(tm day) {  // Multi day events can start days before
    tm st = start();
    return (st.tm_year == day.tm_year && st.tm_mon == day.tm_mon && st.tm_mday == day.tm_mday);
  }

  bool is_all_day() {  // All day events have a DTSTART;VALUE=DATE with a date, normal events a DTSTART with datetime
    std::string dt = property("VEVENT", "DTSTART;VALUE=DATE");
    if (!dt.empty()) { return true; }
    std::string dt_plain = property("VEVENT", "DTSTART");
    return (dt_plain.length() == 8 && dt_plain.find('T') == std::string::npos);
  }

  bool covers_day(tm day_start) {
    if (is_all_day()) {
      std::string dur = duration();
      if (!dur.empty() && dur.front() == 'P' && dur.back() == 'D') {
        int duration_days = std::atoi(dur.substr(1, dur.length() - 2).c_str());
        if (duration_days > 0) {
          int day_num = (day_start.tm_year + 1900) * 10000 + (day_start.tm_mon + 1) * 100 + day_start.tm_mday;
          std::string dtstart = property("VEVENT", "DTSTART;VALUE=DATE");
          if (dtstart.empty()) { dtstart = property("VEVENT", "DTSTART"); }
          int start_num = std::atoi(dtstart.substr(0, 8).c_str());
          return day_num >= start_num && day_num < start_num + duration_days;
        }
      }
    }
    return true;
  }
};
