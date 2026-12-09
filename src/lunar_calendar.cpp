#include "lunar_calendar.hpp"
#include <cmath>

namespace neon85 {

namespace {

constexpr double kPi = 3.14159265358979323846;

const char* kCan[10] = {"Giáp", "Ất", "Bính", "Đinh", "Mậu", "Kỷ", "Canh", "Tân", "Nhâm", "Quý"};
const char* kChi[12] = {"Tý", "Sửu", "Dần", "Mão", "Thìn", "Tỵ", "Ngọ", "Mùi", "Thân", "Dậu", "Tuất", "Hợi"};
const char* kChiMonth[12] = {"Dần", "Mão", "Thìn", "Tỵ", "Ngọ", "Mùi", "Thân", "Dậu", "Tuất", "Hợi", "Tý", "Sửu"};

const char* kTietKhi[24] = {
    "Xuân Phân", "Thanh Minh", "Cốc Vũ", "Lập Hạ", "Tiểu Mãn", "Mang Chủng",
    "Hạ Chí", "Tiểu Thử", "Đại Thử", "Lập Thu", "Xử Thử", "Bạch Lộ",
    "Thu Phân", "Hàn Lộ", "Sương Giáng", "Lập Đông", "Tiểu Tuyết", "Đại Tuyết",
    "Đông Chí", "Tiểu Hàn", "Đại Hàn", "Lập Xuân", "Vũ Thủy", "Kinh Trập",
};

int getNewMoonDay(double k, double timeZone) {
  double T = k / 1236.85;
  double T2 = T * T;
  double T3 = T2 * T;
  double dr = kPi / 180.0;
  double Jd1 = 2415020.75933 + 29.53058868 * k + 0.0001178 * T2 - 0.000000155 * T3;
  Jd1 += 0.00033 * std::sin((166.56 + 132.87 * T - 0.009173 * T2) * dr);
  double M = 359.2242 + 29.10535608 * k - 0.0000333 * T2 - 0.00000347 * T3;
  double Mpr = 306.0253 + 385.81691806 * k + 0.0107306 * T2 + 0.00001236 * T3;
  double F = 21.2964 + 390.67050646 * k - 0.0016528 * T2 - 0.00000239 * T3;
  double C1 = (0.1734 - 0.000393 * T) * std::sin(M * dr) + 0.0021 * std::sin(2 * dr * M);
  C1 -= 0.4068 * std::sin(Mpr * dr) + 0.0161 * std::sin(dr * 2 * Mpr);
  C1 -= 0.0004 * std::sin(dr * 3 * Mpr);
  C1 += 0.0104 * std::sin(dr * 2 * F) - 0.0051 * std::sin(dr * (M + Mpr));
  C1 -= 0.0074 * std::sin(dr * (M - Mpr)) + 0.0004 * std::sin(dr * (2 * F + M));
  C1 -= 0.0004 * std::sin(dr * (2 * F - M)) - 0.0006 * std::sin(dr * (2 * F + Mpr));
  C1 += 0.001 * std::sin(dr * (2 * F - Mpr)) + 0.0005 * std::sin(dr * (2 * Mpr + M));
  double deltat = (T < -11.0)
      ? (0.001 + 0.000839 * T + 0.0002261 * T2 - 0.00000845 * T3 - 0.000000081 * T * T3)
      : (-0.000278 + 0.000265 * T + 0.000262 * T2);
  double JdNew = Jd1 + C1 - deltat;
  return static_cast<int>(std::floor(JdNew + 0.5 + timeZone / 24.0));
}

double getSunLongitudeDeg(double jdn, double timeZone) {
  double T = (jdn - 2451545.5 - timeZone / 24.0) / 36525.0;
  double T2 = T * T;
  double dr = kPi / 180.0;
  double M = 357.5291 + 35999.0503 * T - 0.0001559 * T2 - 0.00000048 * T * T2;
  double L0 = 280.46645 + 36000.76983 * T + 0.0003032 * T2;
  double DL = (1.9146 - 0.004817 * T - 0.000014 * T2) * std::sin(dr * M);
  DL += (0.019993 - 0.000101 * T) * std::sin(dr * 2 * M) + 0.00029 * std::sin(dr * 3 * M);
  double L = (L0 + DL) * dr;
  L -= kPi * 2.0 * std::floor(L / (kPi * 2.0));
  return (L / kPi) * 180.0;
}

int getSunLongitudeSector(int dayNumber, double timeZone) {
  return static_cast<int>(std::floor(getSunLongitudeDeg(dayNumber + 0.5, timeZone) / 30.0));
}

int getLunarMonth11(int yy, double timeZone) {
  double off = jdFromDate(31, 12, yy) - 2415021;
  double k = std::floor(off / 29.530588853);
  int nm = getNewMoonDay(k, timeZone);
  int sunLong = getSunLongitudeSector(nm, timeZone);
  if (sunLong >= 9) {
    nm = getNewMoonDay(k - 1, timeZone);
  }
  return nm;
}

int getLeapMonthOffset(int a11, double timeZone) {
  double k = std::floor((a11 - 2415021.076998695) / 29.530588853 + 0.5);
  int last = 0;
  int i = 1;
  int arc = getSunLongitudeSector(getNewMoonDay(k + i, timeZone), timeZone);
  do {
    last = arc;
    i++;
    arc = getSunLongitudeSector(getNewMoonDay(k + i, timeZone), timeZone);
  } while (arc != last && i < 14);
  return i - 1;
}

std::string getHolidayLabel(int solarDay, int solarMonth, int lunarDay, int lunarMonth, bool isLeap) {
  if (!isLeap) {
    if (lunarMonth == 1 && lunarDay >= 1 && lunarDay <= 3) return "Tết Nguyên Đán";
    if (lunarMonth == 1 && lunarDay == 15) return "Rằm Tháng Giêng";
    if (lunarMonth == 3 && lunarDay == 10) return "Giỗ Tổ Hùng Vương";
    if (lunarMonth == 4 && lunarDay == 15) return "Lễ Phật Đản";
    if (lunarMonth == 5 && lunarDay == 5) return "Tết Đoan Ngọ";
    if (lunarMonth == 7 && lunarDay == 15) return "Lễ Vu Lan";
    if (lunarMonth == 8 && lunarDay == 15) return "Tết Trung Thu";
    if (lunarMonth == 10 && lunarDay == 15) return "Tết Hạ Nguyên";
    if (lunarMonth == 12 && lunarDay == 23) return "Ông Công Ông Táo";
    if (lunarMonth == 12 && lunarDay >= 29) return "Tất Niên";
  }
  if (solarMonth == 1 && solarDay == 1) return "Tết Dương Lịch";
  if (solarMonth == 2 && solarDay == 14) return "Lễ Tình Nhân";
  if (solarMonth == 3 && solarDay == 8) return "Quốc Tế Phụ Nữ";
  if (solarMonth == 4 && solarDay == 30) return "Ngày Giải Phóng Miền Nam";
  if (solarMonth == 5 && solarDay == 1) return "Quốc Tế Lao Động";
  if (solarMonth == 6 && solarDay == 1) return "Quốc Tế Thiếu Nhi";
  if (solarMonth == 9 && solarDay == 2) return "Quốc Khánh Việt Nam";
  if (solarMonth == 10 && solarDay == 20) return "Phụ Nữ Việt Nam";
  if (solarMonth == 11 && solarDay == 20) return "Ngày Nhà Giáo Việt Nam";
  if (solarMonth == 12 && solarDay == 25) return "Lễ Giáng Sinh";
  return "";
}

} // namespace

int jdFromDate(int dd, int mm, int yy) {
  int a = (14 - mm) / 12;
  int y = yy + 4800 - a;
  int m = mm + 12 * a - 3;
  int jd = dd + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045;
  if (jd < 2299161) {
    jd = dd + (153 * m + 2) / 5 + 365 * y + y / 4 - 32083;
  }
  return jd;
}

VietnameseLunarDate getVietnameseLunarDate(int dd, int mm, int yy) {
  const double timeZone = 7.0;
  int dayNumber = jdFromDate(dd, mm, yy);
  double k = std::floor((dayNumber - 2415021.076998695) / 29.530588853);
  int monthStart = getNewMoonDay(k + 1.0, timeZone);
  if (monthStart > dayNumber) {
    monthStart = getNewMoonDay(k, timeZone);
  }
  double nextK = std::floor((monthStart - 2415021.076998695) / 29.530588853 + 0.5) + 1.0;
  int nextMonthStart = getNewMoonDay(nextK, timeZone);
  int monthLength = (nextMonthStart - monthStart >= 30) ? 30 : 29;

  int a11 = getLunarMonth11(yy, timeZone);
  int b11 = a11;
  int lunarYear;
  if (a11 >= monthStart) {
    lunarYear = yy;
    a11 = getLunarMonth11(yy - 1, timeZone);
  } else {
    lunarYear = yy + 1;
    b11 = getLunarMonth11(yy + 1, timeZone);
  }

  int lunarDay = dayNumber - monthStart + 1;
  int diff = static_cast<int>(std::floor((monthStart - a11) / 29.0));
  bool isLeap = false;
  int lunarMonth = diff + 11;

  if (b11 - a11 > 365) {
    int leapMonthDiff = getLeapMonthOffset(a11, timeZone);
    if (diff >= leapMonthDiff) {
      lunarMonth = diff + 10;
      if (diff == leapMonthDiff) {
        isLeap = true;
      }
    }
  }
  if (lunarMonth > 12) lunarMonth -= 12;
  if (lunarMonth >= 11 && diff < 4) lunarYear -= 1;

  int cyCan = ((lunarYear + 6) % 10 + 10) % 10;
  int cyChi = ((lunarYear + 8) % 12 + 12) % 12;
  int cmCan = ((lunarYear * 12 + lunarMonth + 3) % 10 + 10) % 10;
  int cmChi = ((lunarMonth - 1) % 12 + 12) % 12;
  int cdCan = ((dayNumber + 9) % 10 + 10) % 10;
  int cdChi = ((dayNumber + 1) % 12 + 12) % 12;

  double sunDeg = getSunLongitudeDeg(dayNumber + 0.5, timeZone);
  double wrappedDeg = std::fmod(std::fmod(sunDeg, 360.0) + 360.0, 360.0);
  int tkIdx = static_cast<int>(std::floor(wrappedDeg / 15.0)) % 24;

  VietnameseLunarDate out;
  out.day = lunarDay;
  out.month = lunarMonth;
  out.year = lunarYear;
  out.isLeap = isLeap;
  out.monthLength = monthLength;
  out.jd = dayNumber;
  out.canChiYear = std::string(kCan[cyCan]) + " " + kChi[cyChi];
  out.canChiMonth = std::string(kCan[cmCan]) + " " + kChiMonth[cmChi];
  out.canChiDay = std::string(kCan[cdCan]) + " " + kChi[cdChi];
  out.tietKhi = kTietKhi[tkIdx];
  out.holidayLabel = getHolidayLabel(dd, mm, lunarDay, lunarMonth, isLeap);
  return out;
}

std::string getLunarMonthShortLabel(int month) {
  if (month == 1) return "Giêng";
  if (month == 12) return "Chạp";
  return std::to_string(month);
}

} // namespace neon85
