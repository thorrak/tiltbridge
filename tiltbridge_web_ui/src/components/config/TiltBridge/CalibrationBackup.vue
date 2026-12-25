<template>
  <div class="bg-white overflow-hidden sm:rounded-lg sm:shadow mt-6">
    <div class="bg-white px-4 py-5 border-b border-gray-200 sm:px-6">
      <h3 class="text-lg leading-6 font-medium text-gray-900">
        {{ $t('calibration.backup.header') }}
      </h3>
      <p class="mt-1 text-sm text-gray-500">
        {{ $t('calibration.backup.description') }}
      </p>
    </div>

    <div class="px-4 py-5 sm:px-6 space-y-4">
      <div v-if="errorMessage" role="alert" class="rounded-md bg-red-50 p-4 text-sm text-red-700">{{ errorMessage }}</div>
      <div v-if="successMessage" role="status" class="rounded-md bg-green-50 p-4 text-sm text-green-700">{{ successMessage }}</div>

      <div v-if="!pendingImport" class="sm:flex sm:gap-3 space-y-3 sm:space-y-0">
        <button type="button" :class="primaryButton" :disabled="busy" @click="exportCalibration">
          {{ $t('calibration.backup.export') }}
        </button>
        <button type="button" :class="secondaryButton" :disabled="busy" @click="fileInput.click()">
          {{ $t('calibration.backup.choose_file') }}
        </button>
        <input ref="fileInput" type="file" accept=".json,application/json" class="hidden" @change="onFileChosen" />
      </div>

      <form v-else @submit.prevent="importSelected">
        <h4 class="text-base font-medium text-gray-900">{{ $t('calibration.backup.review_header') }}</h4>
        <p class="mt-1 text-sm text-gray-500">{{ $t('calibration.backup.review_description') }}</p>

        <div class="mt-4 overflow-x-auto">
          <table class="min-w-full divide-y divide-gray-200 text-sm text-left">
            <thead class="bg-gray-50 text-xs font-medium text-gray-500 uppercase tracking-wider">
              <tr>
                <th scope="col" class="px-4 py-3">{{ $t('calibration.backup.tilt') }}</th>
                <th scope="col" class="px-4 py-3">{{ $t('calibration.backup.on_device') }}</th>
                <th scope="col" class="px-4 py-3">{{ $t('calibration.backup.in_file') }}</th>
              </tr>
            </thead>
            <tbody class="divide-y divide-gray-200 text-gray-500">
              <tr v-for="row in pendingImport" :key="row.name">
                <td class="px-4 py-3 whitespace-nowrap">
                  <label class="flex items-center gap-3 font-medium text-gray-900">
                    <input type="checkbox" v-model="row.selected" :disabled="busy" class="h-4 w-4 rounded border-gray-300 text-blue-600 focus:ring-blue-500" />
                    {{ colorLabel(row.name) }}
                  </label>
                </td>
                <td class="px-4 py-3">{{ describe(row.current) }}</td>
                <td class="px-4 py-3">{{ describe(row.imported) }}</td>
              </tr>
            </tbody>
          </table>
        </div>

        <div class="mt-4 sm:flex sm:gap-3 space-y-3 sm:space-y-0">
          <button type="submit" :class="primaryButton" :disabled="busy || !pendingImport.some(row => row.selected)">
            {{ $t('calibration.backup.import_selected') }}
          </button>
          <button type="button" :class="secondaryButton" :disabled="busy" @click="pendingImport = null">
            {{ $t('sitewide.cancel') }}
          </button>
        </div>
      </form>
    </div>
  </div>
</template>

<script setup>
import { ref } from "vue";
import { useI18n } from "vue-i18n";
import { useCalibrationStore } from "@/stores/CalibrationStore";
import { useConfigStore } from "@/stores/ConfigStore";
import {
  TILT_COLORS,
  hasEquation,
  isCalibrated,
  parseCalibrationFile,
  serializeCalibrationFile
} from "@/utils/calibrationFile";

const buttonBase = "w-full inline-flex justify-center rounded-md border shadow-sm px-4 py-2 text-base font-medium focus:outline-none focus:ring-2 focus:ring-offset-2 focus:ring-blue-500 disabled:opacity-50 disabled:cursor-not-allowed sm:w-auto sm:text-sm";
const primaryButton = `${buttonBase} border-transparent bg-blue-600 text-white hover:bg-blue-700`;
const secondaryButton = `${buttonBase} border-gray-300 bg-white text-gray-700 hover:bg-gray-50`;

const { t: $t } = useI18n();
const calibrationStore = useCalibrationStore();
const configStore = useConfigStore();

const fileInput = ref(null);
const busy = ref(false);
const errorMessage = ref("");
const successMessage = ref("");
// While reviewing a file: [{ name, current, imported, selected }], one entry per color in the file
const pendingImport = ref(null);

function colorLabel(name) {
  return $t(`sitewide.tilt_colors.${name.toLowerCase()}`);
}

function colorList(rows) {
  return rows.map(row => colorLabel(row.name)).join(", ");
}

function describe(tilt) {
  if (!isCalibrated(tilt)) return $t('calibration.backup.not_calibrated');

  const { x0, x1, x2 } = tilt.coefficients;
  let equation = $t('calibration.backup.no_equation');
  if (hasEquation(tilt.coefficients)) {
    equation = `${x0.toFixed(4)} + ${x1.toFixed(4)}x`;
    if (x2 !== 0) equation += ` + ${x2.toFixed(6)}x²`;
  }
  return `${equation} (${$t('calibration.backup.point_count', tilt.points.length)})`;
}

// Runs one action at a time, clearing the outcome of the previous one
async function run(action) {
  busy.value = true;
  errorMessage.value = "";
  successMessage.value = "";
  try {
    await action();
  } finally {
    busy.value = false;
  }
}

async function readDevice() {
  try {
    return await calibrationStore.getAllCalibrations();
  } catch {
    errorMessage.value = $t('calibration.backup.errors.read_device');
    return null;
  }
}

function exportCalibration() {
  return run(async () => {
    const tilts = await readDevice();
    if (!tilts) return;

    const url = URL.createObjectURL(new Blob([serializeCalibrationFile(tilts)], { type: "application/json" }));
    const link = document.createElement("a");
    link.href = url;
    link.download = `${configStore.mdnsID || "tiltbridge"}-calibration.json`;
    link.click();
    URL.revokeObjectURL(url);
  });
}

function onFileChosen(event) {
  const file = event.target.files[0];
  if (!file) return;

  return run(async () => {
    const text = await file.text();
    event.target.value = "";  // Allow the same file to be chosen again

    let imported;
    try {
      imported = parseCalibrationFile(text);
    } catch (error) {
      errorMessage.value = $t(`calibration.backup.errors.${error.reason ?? "invalid"}`);
      return;
    }

    const current = await readDevice();
    if (!current) return;

    pendingImport.value = TILT_COLORS.filter(name => name in imported).map(name => ({
      name,
      current: current[name],
      imported: imported[name],
      // Leave uncalibrated colors alone unless asked, so that an import doesn't wipe a calibration by default
      selected: isCalibrated(imported[name])
    }));
  });
}

function importSelected() {
  return run(async () => {
    const succeeded = [];
    const failed = [];
    for (const row of pendingImport.value.filter(row => row.selected)) {
      const saved = await calibrationStore.replaceCalibration(row.name, row.imported);
      (saved ? succeeded : failed).push(row);
    }

    if (succeeded.length > 0) {
      successMessage.value = $t('calibration.backup.import_success', { colors: colorList(succeeded) });
    }
    if (failed.length > 0) {
      errorMessage.value = $t('calibration.backup.errors.import_failed', { colors: colorList(failed) });
    }
    pendingImport.value = null;
  });
}
</script>
