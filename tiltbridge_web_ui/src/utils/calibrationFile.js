// The calibration export file:
//
//   {
//     "format": "tiltbridge-calibration",
//     "version": 1,
//     "tilts": {
//       "Red": { "coefficients": { "x0": 0, "x1": 1, "x2": 0 }, "points": [[1.050, 1.048]] },
//       ...
//     }
//   }
//
// Each point is [raw gravity, actual gravity]. Increase the version if a change would stop an older reader from
// understanding the file, and keep reading the earlier versions.

const FORMAT = "tiltbridge-calibration";
const VERSION = 1;

// Names match the firmware's tilt_color_names, and the position is the color number used by the API
export const TILT_COLORS = ["Red", "Green", "Black", "Purple", "Orange", "Blue", "Yellow", "Pink"];

export class CalibrationFileError extends Error {
    // reason is "invalid" or "unsupported_version"
    constructor(reason) {
        super(reason);
        this.reason = reason;
    }
}

function isObject(value) {
    return typeof value === "object" && value !== null && !Array.isArray(value);
}

function parseTilt(tilt) {
    const coefficients = tilt?.coefficients;
    const points = tilt?.points;

    if (!isObject(coefficients) || !["x0", "x1", "x2"].every(key => Number.isFinite(coefficients[key]))) {
        throw new CalibrationFileError("invalid");
    }
    if (!Array.isArray(points) ||
        !points.every(point => Array.isArray(point) && point.length === 2 && point.every(Number.isFinite))) {
        throw new CalibrationFileError("invalid");
    }

    return {
        coefficients: { x0: coefficients.x0, x1: coefficients.x1, x2: coefficients.x2 },
        points
    };
}

export function serializeCalibrationFile(tilts) {
    return JSON.stringify({ format: FORMAT, version: VERSION, tilts }, null, 2);
}

// Returns { colorName: { coefficients, points } }, or throws a CalibrationFileError
export function parseCalibrationFile(text) {
    let file;
    try {
        file = JSON.parse(text);
    } catch {
        throw new CalibrationFileError("invalid");
    }

    if (!isObject(file) || file.format !== FORMAT) {
        throw new CalibrationFileError("invalid");
    }
    if (file.version !== VERSION) {
        throw new CalibrationFileError("unsupported_version");
    }
    if (!isObject(file.tilts) || Object.keys(file.tilts).length === 0 ||
        !Object.keys(file.tilts).every(name => TILT_COLORS.includes(name))) {
        throw new CalibrationFileError("invalid");
    }

    return Object.fromEntries(Object.entries(file.tilts).map(([name, tilt]) => [name, parseTilt(tilt)]));
}

export function hasEquation({ x0, x1, x2 }) {
    return x0 !== 0 || x1 !== 1 || x2 !== 0;
}

export function isCalibrated(tilt) {
    return hasEquation(tilt.coefficients) || tilt.points.length > 0;
}
