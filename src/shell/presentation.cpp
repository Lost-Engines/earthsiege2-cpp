#include "presentation.h"
#include <array>
namespace earthsiege2 {
auto movie_name(int id) -> std::string_view {
  constexpr std::array<std::string_view, 86> names{
      "PT1",   "PT2",   "PT3",     "PT4",     "PT5",     "PT6",      "RC1",      "RC2",  "RC3",
      "RC4",   "RC5",   "AS1",     "AS2",     "AS3",     "AS4",      "AS5",      "AS6",  "AS7",
      "ES1",   "ES2",   "ES3",     "ES4",     "RS1",     "RS2",      "RS3",      "RS4",  "SC1",
      "SC2",   "SC3",   "SC4",     "SC5",     "RD1",     "RD2",      "RD3",      "RD4",  "SP1",
      "GD1",   "GD2",   "GD3",     "GD4",     "EX1",     "EX2",      "EX3",      "EX4",  "RF1",
      "RF2",   "RF3",   "RF4",     "CO1",     "CO2",     "CO3",      "CO4",      "FL1",  "FL2",
      "FL3",   "FL4",   "SK1",     "SK2",     "SK3",     "SK4",      "SV1",      "SV2",  "SV3",
      "SV4",   "HC1",   "HC2",     "HC3",     "HC4",     "INTR_PT1", "INTR_PT2", "C1",   "C2",
      "C3",    "C4",    "C5",      "ALPH_TH", "DELT_TH", "OMIC_TH",  "BRAV_TH",  "LUNA", "TRANSM3",
      "END1A", "DEATH", "VICTORY", "CREDITS", "DROPSHIP"};
  return id >= 0 && size_t(id) < names.size() ? names[id] : std::string_view{};
}
} // namespace earthsiege2
