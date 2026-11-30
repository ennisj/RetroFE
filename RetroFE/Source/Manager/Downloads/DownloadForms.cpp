/* This file is part of RetroFE.
 *
 * RetroFE is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * RetroFE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with RetroFE.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "../../Forms/BuiltinForms.h"

// The emulator download screens, opened from Add a launcher and Add a
// system. Served by DownloadProvider (prefix "download"). Add a launcher's
// Emulator and Core rows open the two lists as pickers (pickFor): installed
// ones are picked, and a file can be chosen instead.
namespace
{

// The built-in emulators. Opening it lists them at once and checks their
// releases in the background; Check again asks again. As a picker, Add
// Custom Emulator first: the program file, as Add a launcher's Program row
// chose it before.
const char* const downloadEmulatorsForm = R"(
<form id="download-emulators" title="Download an emulator" focus="download:customEmulator" marked="download:justInstalled">
  <note bind="download:unsupported"/>
  <note bind="download:checkStatus" visibleWhen="download:supported"/>
  <value label="Last checked at" bind="download:checkedAt" visibleWhen="download:supported"/>
  <list label="Warnings" bind="download:warnings" visibleWhen="download:hasWarnings"/>
  <file label="Add Custom Emulator" bind="download:customEmulator" pick="yes" start="download:customEmulatorFolder" hint="Choose its program" visibleWhen="download:picking"
        help="An emulator you have already: choose its program file."/>
  <results columns="Version|Status" bind="download:emulators" open="download-emulator" visibleWhen="download:supported"/>
  <link label="RetroArch cores" open="download-cores" visibleWhen="download:showsCoresLink"/>
  <actions>
    <button label="Check again" action="download.check" visibleWhen="download:supported"/>
  </actions>
</form>
)";

// One emulator (param:id, e.g. emulator-duckstation)
const char* const downloadEmulatorForm = R"(
<form id="download-emulator" title="Emulator" bind="download:name">
  <note bind="download:unsupported"/>
  <note bind="download:description" visibleWhen="download:supported"/>
  <value label="Installed" bind="download:installed" visibleWhen="download:supported"/>
  <value label="Available" bind="download:available" visibleWhen="download:supported"/>
  <value label="Download size" bind="download:size" visibleWhen="download:supported"/>
  <value label="Comes from" bind="download:source" visibleWhen="download:supported"/>
  <value label="Launcher" bind="download:launcher" visibleWhen="download:supported"/>
  <note bind="download:progress"/>
  <progress bind="download:fraction"/>
  <note value="Leaving this screen stops the download." visibleWhen="download:installingHere"/>
  <note bind="download:message"/>
  <link label="Cores" open="download-cores" visibleWhen="download:showsCores"/>
  <actions>
    <button label="Install" action="download.install" visibleWhen="download:canInstall"/>
    <button label="Update" action="download.update" visibleWhen="download:canUpdate"/>
    <button label="Remove" action="download.remove" visibleWhen="download:isInstalled"
            confirm="Remove {bind:download:name}? Its settings and saves stay in {bind:download:folderPath}."/>
    <button label="Stop" action="download.stop" visibleWhen="download:runningHere"/>
  </actions>
</form>
)";

// RetroArch's cores from libretro's nightly builds, installed ones first. As
// a picker, Add Custom Core first: a core file, as Add a launcher's Core row
// chose it before.
const char* const downloadCoresForm = R"(
<form id="download-cores" title="RetroArch cores" focus="download:customCore" marked="download:justInstalled">
  <note bind="download:unsupported"/>
  <file label="Add Custom Core" bind="download:customCore" pick="yes" start="download:customCoreFolder" filter="RetroArch cores" pattern="*.dll;*.so;*.dylib"
        hint="Choose its file" visibleWhen="download:picking" help="A core you have already: choose its file."/>
  <note value="Install RetroArch first: cores run in it." visibleWhen="download:needsRetroArch"/>
  <results bind="download:retroArchLink" open="download-emulator" visibleWhen="download:needsRetroArch"/>
  <note bind="download:coresStatus" visibleWhen="download:hasRetroArch"/>
  <list label="Warnings" bind="download:coreWarnings" visibleWhen="download:hasCoreWarnings"/>
  <text label="Search" bind="download:coreQuery" live="yes" hint="Core name or file" visibleWhen="download:hasRetroArch"/>
  <choice label="System" bind="download:coreSystem" options="download:coreSystems" picker="yes" visibleWhen="download:hasRetroArch"/>
  <results columns="Version|Status" bind="download:cores" open="download-core" param="core" limit="1000" visibleWhen="download:coresReady"
           empty="No cores listed."/>
  <actions>
    <button label="Check again" action="download.checkCores" visibleWhen="download:hasRetroArch"/>
  </actions>
</form>
)";

// One core (param:core, e.g. genesis_plus_gx)
const char* const downloadCoreForm = R"(
<form id="download-core" title="Core" bind="download:name">
  <note bind="download:unsupported"/>
  <note bind="download:description" visibleWhen="download:supported"/>
  <value label="System" bind="download:system" visibleWhen="download:supported"/>
  <value label="Installed" bind="download:installed" visibleWhen="download:supported"/>
  <value label="Available" bind="download:available" visibleWhen="download:supported"/>
  <value label="Comes from" bind="download:source" visibleWhen="download:supported"/>
  <value label="Launcher" bind="download:launcher" visibleWhen="download:supported"/>
  <note bind="download:progress"/>
  <progress bind="download:fraction"/>
  <note value="Leaving this screen stops the download." visibleWhen="download:installingHere"/>
  <note bind="download:message"/>
  <actions>
    <button label="Install" action="download.install" visibleWhen="download:canInstall"/>
    <button label="Update" action="download.update" visibleWhen="download:canUpdate"/>
    <button label="Remove" action="download.remove" visibleWhen="download:isInstalled"
            confirm="Remove {bind:download:name} and its launcher? RetroArch's settings and saves stay."/>
    <button label="Stop" action="download.stop" visibleWhen="download:runningHere"/>
  </actions>
</form>
)";

}

Forms::BuiltinTable Forms::downloadsForms()
{
    return {
        { "download-emulators", downloadEmulatorsForm },
        { "download-emulator", downloadEmulatorForm },
        { "download-cores", downloadCoresForm },
        { "download-core", downloadCoreForm },
    };
}
