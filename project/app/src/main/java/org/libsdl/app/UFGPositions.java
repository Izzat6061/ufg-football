// UFG_MODIFIED_NOTICE: Russian player-position labels, 2026-10-18.
package org.libsdl.app;
import java.util.Locale;

/** Display positions only; native formation and movement roles stay separate. */
final class UFGPositions {
  static String shortLabel(String value) {
    if (value == null || value.trim().isEmpty())
      return "—";
    String role = value.trim().toUpperCase(Locale.ROOT);
    switch (role) {
      case "GK":
      case "ВР":
        return "ВР";
      case "CB":
      case "ЦЗ":
        return "ЦЗ";
      case "LB":
      case "LWB":
      case "ЛЗ":
        return "ЛЗ";
      case "RB":
      case "RWB":
      case "ПЗ":
        return "ПЗ";
      case "DM":
      case "DMF":
      case "CDM":
      case "ОПЗ":
        return "ОПЗ";
      case "CM":
      case "CMF":
      case "ЦПЗ":
        return "ЦПЗ";
      case "AM":
      case "AMF":
      case "CAM":
      case "АПЗ":
        return "АПЗ";
      case "LM":
      case "LMF":
      case "ЛПЗ":
        return "ЛПЗ";
      case "RM":
      case "RMF":
      case "ППЗ":
        return "ППЗ";
      case "LW":
      case "LWF":
      case "ЛН":
        return "ЛН";
      case "RW":
      case "RWF":
      case "ПН":
        return "ПН";
      case "ST":
      case "CF":
      case "ЦН":
        return "ЦН";
      case "SS":
      case "ОФ":
        return "ОФ";
    }
    // Legacy FM-style save roles. Never confuse a left defender with a winger.
    if (role.contains(","))
      return shortLabel(role.substring(0, role.indexOf(',')));
    if (role.startsWith("D/WB") || role.startsWith("WB ") || role.startsWith("D "))
      return role.endsWith(" L") ? "ЛЗ" : role.endsWith(" R") ? "ПЗ" : "ЦЗ";
    if (role.startsWith("DM"))
      return "ОПЗ";
    if (role.startsWith("AM "))
      return role.endsWith(" L") ? "ЛН" : role.endsWith(" R") ? "ПН" : "АПЗ";
    if (role.startsWith("M "))
      return role.endsWith(" L") ? "ЛПЗ" : role.endsWith(" R") ? "ППЗ" : "ЦПЗ";
    if (role.startsWith("F "))
      return "ЦН";
    return "—";
  }
  static String fullLabel(String role) {
    switch (shortLabel(role)) {
      case "ВР":
        return "Вратарь";
      case "ЦЗ":
        return "Центральный защитник";
      case "ЛЗ":
        return "Левый защитник";
      case "ПЗ":
        return "Правый защитник";
      case "ОПЗ":
        return "Опорный полузащитник";
      case "ЦПЗ":
        return "Центральный полузащитник";
      case "АПЗ":
        return "Атакующий полузащитник";
      case "ЛПЗ":
        return "Левый полузащитник";
      case "ППЗ":
        return "Правый полузащитник";
      case "ЛН":
        return "Левый нападающий";
      case "ПН":
        return "Правый нападающий";
      case "ЦН":
        return "Центральный нападающий";
      case "ОФ":
        return "Оттянутый форвард";
      default:
        return "Позиция не указана";
    }
  }
  static String alternatives(String roles) {
    StringBuilder result = new StringBuilder();
    for (String role : roles.split(",")) {
      String label = shortLabel(role);
      if (label.equals("—"))
        continue;
      if (result.length() > 0)
        result.append(" · ");
      result.append(label);
    }
    return result.toString();
  }
}
