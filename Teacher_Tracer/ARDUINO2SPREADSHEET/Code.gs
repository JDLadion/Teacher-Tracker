
/*
  RFID TEACHER ATTENDANCE & LOCATION TRACKER
  Google Apps Script - Code.gs

  GOOGLE SHEET LAYOUT:

  Row 4:
  Teacher ID | Teacher Name | Card ID | Department |
  Last location | Building | Room | Floor | Last scan | Timestamp

  Row 5 onwards:
  One teacher per row.

  FEATURES:
  1. Supports unlimited registered teacher rows.
  2. Searches teachers using RFID Card ID.
  3. Supports single RFID scan.
  4. Supports multiple RFID scans in one array.
  5. Supports multiple RFID readers.
  6. Automatically updates the correct teacher row.
  7. Records Philippine date and time.
*/

// ================================================================
// CONFIGURATION
// ================================================================

const SPREADSHEET_ID = "1PjPPA1FjnHmlJOdtULJCdvnjb_PKNccR3KkOymMbHGk";

const SHEET_NAME = "Teacher_log";

const TZ = "Asia/Manila";

// Multiple RFID cards for testing only.
// These Card IDs must already exist in your Google Sheet.

const TEST_UIDS = [
  "4594F704",
  "F9D43CDD",
  "1234ABCD"
];

// ================================================================
// RFID READER LOCATIONS
// ================================================================

const READERS = {

  "1": {
    location: "Faculty Room",
    building: "Building A",
    room: "Faculty Room",
    floor: "Ground Floor"
  },

  "2": {
    location: "Library",
    building: "Building B",
    room: "Library",
    floor: "Ground Floor"
  }

};


// ================================================================
// MAIN POST FUNCTION
// Receives data from the Python bridge.
// Supports single objects and arrays.
// ================================================================

function doPost(e) {

  const lock = LockService.getScriptLock();

  try {

    lock.waitLock(10000);

    if (!e || !e.postData || !e.postData.contents) {
      return reply({
        status: "error",
        detail: "No POST data received."
      });
    }

    const data = JSON.parse(e.postData.contents);

    // MULTIPLE SCANS
    if (Array.isArray(data)) {

      const results = data.map(function(scan) {

        return processScan(scan);

      });

      return reply({

        status: "batch_complete",

        total: results.length,

        successful: results.filter(function(r) {
          return r.status === "ok";
        }).length,

        failed: results.filter(function(r) {
          return r.status !== "ok";
        }).length,

        results: results

      });

    }

    // SINGLE SCAN
    return reply(processScan(data));

  }

  catch (err) {

    return reply({

      status: "error",

      detail: String(err)

    });

  }

  finally {

    try {
      lock.releaseLock();
    }

    catch (x) {}

  }

}


// ================================================================
// PROCESS ONE RFID SCAN
// ================================================================

function processScan(data) {

  try {

    // Validate incoming data

    if (!data || data.uid == null || data.reader == null) {

      return {

        status: "error",

        detail: "Missing RFID UID or reader number."

      };

    }

    const uid = normalize(data.uid);

    const readerNo = String(data.reader).trim();

    if (!uid) {

      return {

        status: "error",

        detail: "Invalid or empty Card ID."

      };

    }

    // Open spreadsheet

    const sheet = getSheet();

    // Find header columns automatically

    const layout = getLayout(sheet);

    if (!layout) {

      return {

        status: "error",

        detail: "Could not find Card ID header."

      };

    }

    const cols = layout.cols;

    const firstRow = layout.headerRow + 1;

    const lastRow = sheet.getLastRow();

    if (lastRow < firstRow) {

      return {

        status: "unknown",

        uid: uid,

        detail: "No registered teachers found."

      };

    }

    // ============================================================
    // SEARCH ALL REGISTERED CARD IDS
    // ============================================================

    const cards = sheet.getRange(

      firstRow,

      cols["card id"],

      lastRow - firstRow + 1,

      1

    ).getValues();

    let teacherRow = -1;

    for (let i = 0; i < cards.length; i++) {

      if (normalize(cards[i][0]) === uid) {

        teacherRow = firstRow + i;

        break;

      }

    }

    // Card not registered

    if (teacherRow === -1) {

      return {

        status: "unknown",

        uid: uid,

        detail: "Card ID is not registered in Teacher_log."

      };

    }

    // ============================================================
    // GET READER LOCATION
    // ============================================================

    const place = READERS[readerNo];

    if (!place) {

      return {

        status: "no_location",

        reader: readerNo,

        uid: uid,

        detail: "Reader location is not configured."

      };

    }

    // ============================================================
    // UPDATE TEACHER RECORD
    // ============================================================

    const now = new Date();

    put(
      sheet,
      teacherRow,
      cols,
      "last location",
      place.location
    );

    put(
      sheet,
      teacherRow,
      cols,
      "building",
      place.building
    );

    put(
      sheet,
      teacherRow,
      cols,
      "room",
      place.room
    );

    put(
      sheet,
      teacherRow,
      cols,
      "floor",
      place.floor
    );

    put(
      sheet,
      teacherRow,
      cols,
      "last scan",
      Utilities.formatDate(
        now,
        TZ,
        "MMM d, yyyy h:mm a"
      ),
      "@"
    );

    put(
      sheet,
      teacherRow,
      cols,
      "timestamp",
      now,
      "yyyy-mm-dd hh:mm:ss"
    );

    // ============================================================
    // GET TEACHER NAME
    // ============================================================

    const name = cols["teacher name"]

      ? sheet.getRange(
          teacherRow,
          cols["teacher name"]
        ).getValue()

      : "Teacher";

    // SUCCESS RESPONSE

    return {

      status: "ok",

      teacher: String(name),

      uid: uid,

      row: teacherRow,

      reader: readerNo,

      location: place.location,

      building: place.building,

      room: place.room,

      floor: place.floor,

      timestamp: Utilities.formatDate(
        now,
        TZ,
        "yyyy-MM-dd HH:mm:ss"
      )

    };

  }

  catch (err) {

    return {

      status: "error",

      uid: data && data.uid != null
        ? normalize(data.uid)
        : "",

      detail: String(err)

    };

  }

}


// ================================================================
// GET SPREADSHEET AND SHEET
// ================================================================

function getSheet() {

  const ss = SpreadsheetApp.openById(
    SPREADSHEET_ID
  );

  return ss.getSheetByName(SHEET_NAME)
    || ss.getSheets()[0];

}


// ================================================================
// FIND HEADER ROW AND COLUMN NUMBERS
// Searches the first 20 rows.
// ================================================================

function getLayout(sheet) {

  const lastCol = Math.max(
    sheet.getLastColumn(),
    1
  );

  const rows = Math.min(
    Math.max(sheet.getLastRow(), 1),
    20
  );

  const values = sheet.getRange(
    1,
    1,
    rows,
    lastCol
  ).getValues();

  for (let r = 0; r < values.length; r++) {

    const cols = {};

    values[r].forEach(function(value, c) {

      if (value !== "") {

        cols[String(value).trim().toLowerCase()] = c + 1;

      }

    });

    if (cols["card id"]) {

      return {

        headerRow: r + 1,

        cols: cols

      };

    }

  }

  return null;

}


// ================================================================
// UPDATE A CELL USING HEADER NAME
// ================================================================

function put(
  sheet,
  row,
  cols,
  header,
  value,
  format
) {

  const col = cols[header];

  if (!col) return;

  const cell = sheet.getRange(
    row,
    col
  );

  if (format) {

    cell.setNumberFormat(format);

  }

  cell.setValue(value);

}


// ================================================================
// NORMALIZE RFID CARD ID
// Removes spaces and special characters.
// ================================================================

function normalize(v) {

  return String(v)

    .trim()

    .replace(/[^a-zA-Z0-9]/g, "")

    .toUpperCase();

}


// ================================================================
// JSON RESPONSE
// ================================================================

function reply(obj) {

  return ContentService

    .createTextOutput(
      JSON.stringify(obj)
    )

    .setMimeType(
      ContentService.MimeType.JSON
    );

}


// ================================================================
// FORMAT GOOGLE SHEET
// Run once from Apps Script editor.
// ================================================================

function formatSheet() {

  const sheet = getSheet();

  const layout = getLayout(sheet);

  if (!layout) {

    Logger.log(
      "ERROR: Card ID header not found."
    );

    return;

  }

  const first = layout.headerRow + 1;

  const count = 1000 - layout.headerRow;

  const fmt = function(header, format) {

    if (layout.cols[header]) {

      sheet.getRange(

        first,

        layout.cols[header],

        count,

        1

      ).setNumberFormat(format);

    }

  };

  fmt("card id", "@");

  fmt("teacher id", "@");

  fmt("last scan", "@");

  fmt("timestamp", "yyyy-mm-dd hh:mm:ss");

  Logger.log("Sheet formatting completed.");

}


// ================================================================
// TEST MULTIPLE RFID CARDS
// Run this function without Arduino.
// ================================================================

function testScan() {

  const scans = TEST_UIDS.map(function(uid) {

    return {

      reader: "1",

      uid: uid

    };

  });

  const fake = {

    postData: {

      contents: JSON.stringify(scans)

    }

  };

  const result = doPost(fake);

  Logger.log(
    "MULTIPLE CARD TEST RESULTS:"
  );

  Logger.log(
    result.getContent()
  );

}


// ================================================================
// TEST ONE RFID CARD
// ================================================================

function testSingleScan() {

  const fake = {

    postData: {

      contents: JSON.stringify({

        reader: "1",

        uid: "4594F704"

      })

    }

  };

  const result = doPost(fake);

  Logger.log(
    result.getContent()
  );

}


// ================================================================
// CHECK WEB APP STATUS
// ================================================================

function doGet() {

  return ContentService.createTextOutput(

    "RFID Teacher Tracker Web App is running successfully."

  );

}
