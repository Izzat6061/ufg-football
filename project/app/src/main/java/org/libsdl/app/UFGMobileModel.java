// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
package org.libsdl.app;
import java.util.ArrayList;
import java.util.List;

/** Platform-free screen model used by the Android Canvas and desktop layout checks. */
final class UFGMobileModel {
  String kind = "boot", title = "UFG Football 2027", notice = "", homeName = "UFG", awayName = "CPU";
  String homeTitle = "", awayTitle = "", homeLogo = "", awayLogo = "", playerName = "";
  /** Length of an ordinary presentation (native IntroPlan, mobilematchintro.hpp). */
  static final int INTRO_MS = 22300;
  int introMs = INTRO_MS, matchImportance, nextImportance;
  /** 2027.56 its parts, ms: match card from / to, banner, stars, home and away line-up, fade. */
  int[] introPlan = {500, 3300, 8400, 8400, 13400, 17400, 21400};
  /** Time since the picture began to go to black at its end, -1: not now. */
  int introOut = -1;
  static final int INTRO_FADE = 750, INTRO_BLACK = 450, INTRO_OPEN = 950;
  boolean introRunning() { return actualMs < introMs || introOut >= 0; }
  /** The match itself is behind the black already. */
  boolean introOver() { return actualMs >= introMs; }
  /** What is at stake (native MatchImportance), "" for an ordinary match. */
  static String importanceTitle(int importance) {
    switch (importance) {
      case 1: return "ЦЕНТРАЛЬНЫЙ МАТЧ";
      case 2: return "ПЛЕЙ-ОФФ";
      case 3: return "1/4 ФИНАЛА";
      case 4: return "ПОЛУФИНАЛ";
      case 5: return "ФИНАЛ";
      default: return "";
    }
  }
  int epoch, homeScore, awayScore, seconds, actualMs = INTRO_MS;
  int clubID;
  boolean menuMusic;
  float musicVolume = .5f;
  int substitutions;
  int penHome, penAway;
  int competitionScreen, competitionLeague, competitionUser,
      season = 1, competitionStage, nextFixture, nextHome, nextAway, nextRound, addedMinutes,
      periodEnd, matchPhase, homeColor = 0xff2f6fd6, awayColor = 0xffd63a3a;
  String competitionType = "league", competitionName = "";
  // 2027.55: what the match is played for and what it brought (-1: no result yet).
  String eventName = "", eventStage = "", eventProgress = "";
  boolean eventGood;
  int pointsEarned = -1, pointsBonus, pointsTotal;
  // Goals of the running match: side ("0" home, "1" away), minute as text, name, "1" = own goal.
  final List<String[]> goals = new ArrayList<>();
  // 2027.55 presentation: the player in close-up.
  int heroId, heroSide, heroMs, heroLength;
  // The player's own record: points, played, w, d, l, gf, ga, trophies, streak.
  int[] manager;
  /** Division actually played this season (second tier after a relegation). */
  int competitionDivision, divisionLevel = 1, divisionSwaps;
  String partnerDivision = "";
  boolean seasonComplete, forfeitConfirm, transition, resultSaved = true;
  int transitionElapsed, competitionTab;
  final List<int[]> standings = new ArrayList<>(); // team, played, W, D, L, GF, GA, points
  final List<int[]> fixtures = new ArrayList<>(); // id, round, home, away, HG, AG, PH, PA, played
  final List<String[]> seasons = new ArrayList<>();
  String section = "";
  int broadcastPhase, broadcastElapsed, celebrationWipeStart = 11017;
  /** 2027.52 offside replay: 1 slow-motion run, 2 freeze frame; who, by how much. */
  int offsideReplay;
  int sentOffMs = -1;  // 2027.57 a sent-off player walks off: ms of the scene, -1 when there is none
  String sentOffName = "";
  String offsideName = "";
  float offsideDist, offsideReveal;
  String scorerName = "", scorerClub = "";
  int scorerGoals, scorerNumber, scorerAccent = 0xff79d7fa;
  boolean scorerOwnGoal, celebrationSkippable;
  long snapshotTime;
  boolean liveLineup;
  boolean roomConnected, roomActive;
  int roomRole;
  String roomClub = "", roomPeer = "", roomStatus = "", roomAddress = "";
  boolean marketActive;
  String marketClub = "";
  long transferBudget, wageBudget;
  long purchaseEvent;
  int purchasedPlayer;
  final List<PlayerCard> introHome = new ArrayList<>(), introAway = new ArrayList<>();
  final List<PlayerCard> market = new ArrayList<>();
  final List<Team> marketClubs = new ArrayList<>();
  boolean defending, offside, clearance;
  int training;            // 2027.47: training card of the live drill (0 = real match)
  boolean trainingDrill;   // drills draw no scoreboard (UFGTrainingOverlay draws their HUD)
  String matchMessage = "";
  boolean settings, showAbout;
  final List<Team> teams = new ArrayList<>();
  final List<Item> items = new ArrayList<>();
  final List<String> notes = new ArrayList<>();
  final List<String[]> stats = new ArrayList<>();
  final List<String[]> roster = new ArrayList<>();
  final List<PlayerCard> cards = new ArrayList<>();
  final List<Item> tactics = new ArrayList<>();
  /** 2027 career (footballer / coach); careerLive = mode of the running career match. */
  final Career career = new Career();
  int careerLive;
  int[] coachPlan = {0, 1, 1, 1, 1};  // formation, mentality, pressing, tempo, width
  Quick coachCase;
  // 2027.57 the live trailer: ms of the film, whether it moves, its cuts
  // (UFGTrailerFilm.TITLE ..) and the surnames of the five players.
  int trailerMs;
  boolean trailerRuns;
  int[] trailerPlan;
  String[] trailerNames;
  static final class Career {
    int mode, club, season = 1, day = 1, daysToMatch, energy, morale, trust, sessions, maxSessions = 2;
    String clubName = "", league = "", name = "", role = "CF", avg = "—";
    int overall, age, goals, assists, apps, seasonGoals, seasonAssists, seasonApps, goalTarget,
        appsTarget, contract, lastRating;
    long salary, value;
    int formation, mentality = 1, pressing = 1, tempo = 1, width = 1, focus, sharpness, fitness, wins,
        draws, losses, placeTarget, place, clubs, nextHome, nextAway, nextRound;
    boolean seasonComplete;
    int talk = -1, sacked, trophies, injury, scoutPlace, scoutRating, clubRating;
    long budget;
    String eventTitle = "", eventText = "", scoutForm = "", scoutStar = "";
    final List<String> eventChoices = new ArrayList<>();
    int[] attr = new int[6], xp = new int[6];
    final List<int[]> table = new ArrayList<>(); // team, played, W, D, L, GF, GA, points
    final List<int[]> fixtures = new ArrayList<>(); // round, home, away, HG, AG, played
    final List<String> news = new ArrayList<>();
    final List<String[]> offers = new ArrayList<>(); // club, name, salary, years, expires
    // name, role, rating, starter, id, energy, role in the formation, out of position
    final List<String[]> squad = new ArrayList<>();
    // 2027.61
    int team, fans, status = 2, caps, number, perkPoints;
    long money;
    boolean captain, mark, reportOpen, rivalStudied;
    String statusName = "", statusHint = "", task = "", mood = "", rivalClue = "", rivalStyle = "",
           rivalFormation = "", rivalDanger = "", rivalWeak = "", rivalStar = "";
    int rivalStarRating, prepAttack, prepDefence, stamina, setPieces, office, samePlan, coachAvg;
    int[] risk = new int[3], known = new int[5];
    final List<String[]> perks = new ArrayList<>(); // name, note, taken
    final List<String[]> staff = new ArrayList<>(); // name, note, level, fee, fee of the next level
    final List<String[]> offices = new ArrayList<>(); // name, note
    final List<String[]> skills = new ArrayList<>(); // name, note, level, percent to the next one
    Quick quick;
    Report report;
  }
  /** A match played by its decisions, or a case of a live match. */
  static final class Quick {
    int mode, minute, home, away, homeGoals, awayGoals;
    boolean finished;
    String title = "", text = "";
    final List<String> choices = new ArrayList<>(), hints = new ArrayList<>();
    final List<String[]> feed = new ArrayList<>(); // minute, kind (1 our goal, 2 theirs, 3 good, 4 bad), text
  }
  /** Why a match ended as it did. */
  static final class Report {
    int home, away, homeGoals, awayGoals, rating;
    String mark = "—", note = "";
    final List<String[]> factors = new ArrayList<>(); // value, name, why
    final List<String[]> changes = new ArrayList<>(); // name, before, after
  }
  static final class PlayerCard {
    int id, slot, rating, age, clubID, leagueID;
    String name = "", role = "", slotRole = "", avatar = "", sourceID = "", model = "", reason = "";
    String clubCode = "", clubName = "", clubLogo = "", alternateRoles = "", ratingSource = "UFG";
    float x = .5f, y = .5f, energy = 1;
    boolean active, blocked, owned, canBuy;
    float height;
    int weight;
    long price;
    int[] stats = new int[9], detailStats = new int[6];
  }
  static final class Team {
    int leagueID;
    int colour1 = 0xff2f6fd6, colour2 = 0xffffffff;
    int rating;  // squad average 0..99 (0 = unknown)
    String code = "";
    boolean playable = true;
    int id;
    String name, shortName, logo, league;
    Team(int id, String name, String shortName, String logo, String league) {
      this.id = id;
      this.name = name;
      this.shortName = shortName;
      this.logo = logo;
      this.league = league;
    }
  }
  static final class Item {
    String id = "", type = "button", label = "", text = "", selected = "";
    float value;
    boolean enabled = true;
    final List<String[]> options = new ArrayList<>();
  }
  Team team(int id) {
    for (Team team : teams)
      if (team.id == id)
        return team;
    return teams.isEmpty() ? null : teams.get(0);
  }
  /** Club by its full name (match screens only know the names); null if unknown. */
  Team teamByName(String name) {
    if (name == null || name.isEmpty())
      return null;
    for (Team team : teams)
      if (name.equals(team.name))
        return team;
    return null;
  }
}
