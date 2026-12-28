.. include:: ../global.rst

Cloud Service Setup
===================

Once your Tiltbridge has completed the :doc:`initial_setup` process it is ready to begin scanning for `Tilt Hydrometers`_ and
relay their gravity readings to the cloud. At the moment, TiltBridge supports a number of cloud service targets for this data:


Endpoints
---------


Officially Supported Endpoints
==============================

Officially supported endpoints are officially tested and supported by the author of TiltBridge. These endpoints are known to
work with the latest version of TiltBridge as of the last major release.

* `Fermentrack`_
* `BrewPi Remix`_
* Fermentrack 2 / Fermentrack.net
* `Brewers Friend`_
* Google Sheets
* `Brewfather`_
* `Taplist.io`_


Community Supported Endpoints
=============================

Community supported endpoints are endpoints that have been added by contributors to the project. These endpoints are not
officially tested, documented, or supported by the author of TiltBridge, but have not been reported as broken by the 
community.

* `Grainfather`_
* `BrewStatus`_
* `Taplist.io`_
* Home Assistant/MQTT

.. note:: If you use one of these endpoints, please let me know if the documentation here is incorrect, or if you encounter any issues. Although I cannot guarantee support for these, I will do my best to help you get them working.


Setting up TiltBridge for Legacy Fermentrack
--------------------------------------------

The TiltBridge was designed by the primary author of `Fermentrack`_ and is designed with Fermentrack support in mind.
In most cases, your TiltBridge can be linked to a single Fermentrack installation from directly within the Fermentrack
app as part of the "Add Gravity Sensor" workflow. The configuration can also be re-sent to TiltBridge by clicking the
"Update TiltBridge Automatically" button from the "Manage Sensor" page for the Tilt Hydrometer linked to the TiltBridge.

Adding the TiltBridge to Legacy Fermentrack
*******************************************

#. Connect to your Fermentrack installation and log in (if necessary)
#. From the Device menu choose ``Add Gravity Sensor``
#. On the resulting page, choose ``Tilt Hydrometer`` and then select the connection type ``TiltBridge``
#. Click the ``Add New TiltBridge`` link. Fermentrack will automatically scan for TiltBridge devices on your network.
#. If your TiltBridge device appears, click the "Add" button. Fermentrack will attempt to complete the remaining setup steps automatically. Proceed to Adding Tiltbridge-connected Tilts to Fermentrack
#. If your TiltBridge device **is not** in the list you will need to add it manually. In the form at the bottom of the page, enter the mDNS ID you selected during :doc:`initial_setup` and enter a name by which Fermentrack will identify your TiltBridge.
#. Click the `Create TiltBridge` button. Fermentrack now knows to expect your TiltBridge, but you will need to finish the setup on the TiltBridge manually.


If you need to manually configure the TiltBridge
################################################

If Fermentrack was not able to automatically configure your TiltBridge (either because the automatic configuration failed
or because you created the TiltBridge manually) you will need to manually set the Fermentrack URL on the TiltBridge
settings page.

#. Identify the IP address of your Fermentrack installation
#. On a device connected to the same network as the TiltBridge, navigate to http://tiltbridge.local/ (replace tiltbridge in this URL with the mDNS name you set during initial setup)
#. Click the ``Settings`` link at the top of the dashboard
#. Choose the ``Target Settings`` tab and then select ``Fermentrack/BrewPi-Remix Settings``
#. In the ``Target URL`` field enter http://<fermentrack_ip_address>/tiltbridge/ and click ``Update``

Fermentrack and TiltBridge are now configured to properly communicate. You can now set up Tilts connected using
TiltBridge in Fermentrack.


Adding TiltBridge-connected Tilts to Fermentrack
************************************************

Once the TiltBridge and Fermentrack are configured to communicate, you can add the Tilt hydrometers to Fermentrack
that will be pushed via the TiltBridge.

#. Connect to your Fermentrack installation and log in (if necessary)
#. From the Device menu choose ``Add Gravity Sensor``
#. On the resulting page, choose ``Tilt Hydrometer`` and then select the connection type ``TiltBridge``
#. Select the TiltBridge you just set up
#. Enter the name, temp format, and color, and click ``Create Sensor``

Congratulations - your Tilt will now send gravity readings to Fermentrack.



Setting up TiltBridge for BrewPi Remix
---------------------------------------

Tiltbridge will operate natively with `BrewPi Remix`_. Tiltbridge is configured to push to BrewPi Remix by first configuring Tiltbridge to forward Tilts to BrewPi Remix, and then for BrewPi Remix to log the appropriate colors.

Adding the TiltBridge to BrewPi Remix
**************************************

#. Identify the IP address of your BrewPi Remix installation
#. On a device connected to the same network as the TiltBridge, navigate to http://tiltbridge.local/ (replace tiltbridge in this URL with the mDNS name you set during initial setup)
#. Click the ``Settings`` link at the top of the dashboard
#. Choose the ``Target Settings`` tab and then select ``Fermentrack/BrewPi-Remix Settings``
#. In the ``Fermentrack/BrewPi-Remix Settings`` field enter http://<brewpi_remix__ip_address>//brewpi-api.php and click ``Update``

BrewPi Remix and TiltBridge are now configured to communicate appropriately. You can now log Tilts through TiltBridge in BrewPi Remix.

Note: If you have BrewPi Remix configured in multi-chamber mode, the same Tiltbridge configuration applies.  The single URL will forward to all chambers.  You must, however, set each chamber's ``config.cfg`` with the corresponding Tilt color.


Adding TiltBridge-connected Tilts to BrewPi Remix
**************************************************

Once the TiltBridge and BrewPi Remix are configured to communicate, you can add the Tilt hydrometers that will be pushed via the TiltBridge to BrewPi Remix.

#. Connect to your Pi with ssh and login
#. Edit your config file (``sudo nano /home/brewpi/settings/config.cfg``)
#. Add a line at the bottom of this file for the color you would like to report (``tiltColor = Yellow``)
#. Save and exit (``Ctrl-X``, ``y``)
#. Restart the BrewPi Remix Daemon for the changes to take effect (``sudo systemctl restart brewpi``)

Congratulations - your Tilt will now send gravity readings to BrewPi Remix.


Setting up TiltBridge for Brewers Friend
----------------------------------------

With a premium `Brewers Friend`_ account, you can store temperature and gravity readings from your Tilt Hydrometer as
part of your brew logs. After you set up your TiltBridge to push to Brewers Friend, it will create stream devices for
each of the detected Tilts which can then be subsequently attached to your brew logs. To comply with rate limits
placed by Brewer's Friend, data is first sent about 1 minute after startup, and subsequently no more than once every
15 minutes.

Temperatures are sent in the unit selected in the TiltBridge settings, along with a ``temp_unit`` of ``C`` or ``F``.
Brewers Friend converts them to the unit selected in your account.

.. note:: Due to ESP32 hardware limitations, all connections to Brewers Friend are done over HTTP


Configuring the TiltBridge for Brewers Friend
*********************************************

To configure TiltBridge to use Brewer's Friend, you will need to obtain your Brewer's Friend API key and provide it to
TiltBridge.

#. Go to `Brewers Friend`_ and log in to your account
#. Click the ``Profile`` button in the upper right, and click ``Integrations``
#. Copy the API key (not one of the URLs) to your clipboard
#. On a device connected to the same network as the TiltBridge, navigate to http://tiltbridge.local/ (replace tiltbridge in this URL with the mDNS name you set during initial setup)
#. Click the ``Settings`` link at the top of the dashboard
#. Choose the ``Target Settings`` tab and then select ``Brewers Friend``
#. In the ``Brewers Friend API Key`` field paste the API key you copied earlier and click ``Update``

.. note:: The first data "push" will be attempted within 10 seconds of the key first being entered, but due to rate limits it may take up to 15 minutes for data to first appear in Brewer's Friend.


Testing Brewers Friend
**********************

Once the Brewer's Friend API key is provided, the TiltBridge will begin transmitting gravity data once every 15 minutes.
Following the first data transmission, you can easily check in Brewer's Friend to see if the data was received.

#. Go to `Brewers Friend`_ and log in to your account
#. Click the ``Profile`` button in the upper right, and click ``Devices``
#. In the ``Device Settings`` pane click ``Show All`` (to the right of ``All Brew Sessions``)
#. All Tilt devices should appear in the list as ``Stream`` devices and will be identified by their color

.. note:: Per Brewer's Friend guidelines, data is only pushed once every 15 minutes.


Setting up TiltBridge for Google Sheets
---------------------------------------

The Tilt Cloud template uses a master spreadsheet to keep a list of beer logs.
Its attached Google Apps Script receives readings from TiltBridge and writes
them to a separate spreadsheet for each beer. You can use one deployment
for several Tilts.

Preparing Google Sheets to Receive Data
***************************************

#. Sign in to the Google account that will own the logs. Open the
   `Tilt Cloud App for TiltBridge <https://docs.google.com/spreadsheets/d/1IBzUfs7zw_eNfaTvBTGT3Lhivy1DRLcQeS_vssGY4jg/>`_.
#. Choose :menuselection:`File --> Make a copy`. Name the master spreadsheet,
   check the destination folder and click **Make a copy**. The attached
   Apps Script comes with the copy.
#. Open your copy and choose :menuselection:`Extensions --> Apps Script`.
   Review the code in **Code.gs** and the permissions under
   :menuselection:`Overview --> Project OAuth Scopes` before you deploy it.

.. warning::

   The template requests permission to manage all your Google Drive files and
   spreadsheets, see your primary email address and send email as you.
   Consider using a dedicated account. The web app runs as its owner and
   accepts requests without signing in. Anyone with the web app URL can
   submit data. Keep that URL private.

   The template makes each new beer log viewable by anyone with its link,
   grants edit access to the email address in the request and sends that
   address a notification. You do not need to share the master spreadsheet.

Deploying the Web App
*********************

#. In Apps Script choose :menuselection:`Deploy --> New deployment`.
   Select **Web app**. If it is missing, click the gear beside **Select type**
   to enable it.
#. Enter a description. Set **Execute as** to **Me** and **Who has access**
   to **Anyone**. TiltBridge cannot sign in to Google. If your organization
   restricts anonymous access, check with your administrator.
#. Click **Deploy**. If prompted, choose **Authorize access** and select
   the account that owns the copy. Review the project name and requested
   permissions. If you trust the script and agree to the access, select the
   requested permissions and click **Continue**.
#. Copy the **Web app URL** ending in ``/exec``. To find it again, use
   :menuselection:`Deploy --> Manage deployments` and select the active
   deployment. The editor URL, deployment ID and ``/dev`` test URL will not work.
#. Open the ``/exec`` URL in a private browser window while signed out of
   Google. The template should display a message containing the Cloud URL.
   Keep the original ``/exec`` URL for TiltBridge. The browser may redirect
   you to a temporary address.
   If you get a sign-in page, an access error or a script error, resolve it
   before saving the URL on the bridge. An unexpected HTML response can
   cause some firmware versions to restart repeatedly.

For details, see Google's `Apps Script web app guide <https://developers.google.com/apps-script/guides/web>`_.

Configuring the TiltBridge for Google Sheets
********************************************

#. Connect to the same network as your TiltBridge. Open http://tiltbridge.local/
   or use the name or IP address you configured.
#. Under **Configure**, check **Time Zone Offset**. Enter the offset from
   GMT in hours and click **Update** if it needs changing.
#. Open :menuselection:`Cloud Targets --> Google Sheets`. Paste the web app
   URL into **Google Script URL** and enter the log owner's email address in
   **Google Script Email Address**.
#. Enter a **Tilt Sheet Name** for each color to log. For example, enter
   ``Summer Ale`` in **Purple Tilt Sheet Name**. Leave unused colors blank.
   Click **Update** once you have entered all the settings.

Logging a Beer with TiltBridge and Google Sheets
************************************************

Make sure the Tilt appears on the dashboard. Saving the configuration schedules
a send after about five seconds. Subsequent sends are ten minutes apart.

Open the **Beers** tab of the master spreadsheet. Follow the link for your
beer and check the newest row on its **Data** tab. The template looks up
beer names without regard to capitalization. Use a different name for each
batch you want to keep separate. Clear a color's sheet name and click
**Update** to stop logging that color.

If no reading appears, open **Executions** in Apps Script. The browser
check runs ``doGet``. A reading from TiltBridge runs ``doPost``.
If you see only ``doGet`` and ``onOpen``, check the URL, network connection
and error shown under :menuselection:`Cloud Targets --> Google Sheets`.
A TLS handshake failure prevents the reading from reaching the script.

If ``doPost`` ran, check its status and the spreadsheet even if TiltBridge
reports an error. The script can write a row before the bridge receives
the response containing the link.


Setting up TiltBridge for Brewfather
------------------------------------

With a premium `Brewfather`_ account, you can store temperature and gravity readings from your Tilt Hydrometer as
part of your brew logs.

Temperatures are sent in the unit selected in the TiltBridge settings, along with a ``temp_unit`` of ``C`` or ``F``.
Brewfather converts them to the unit selected in your account.

Configuring your TiltBridge for Brewfather
******************************************

TiltBridge will need your Brewfather stream ID in order to post to your Brewfather account.

#. Go to `Brewfather`_ and log in to your account
#. Click the ``Settings`` option in the menu on the left
#. Under "Power-ups" in the lower left corner, click the "switch" next to "Custom Stream" if it is not already toggled
#. Copy just the string of letters/numbers that appears after the start of the URL (http://log.brewfather.net/stream?id=) to your clipboard
#. On a device connected to the same network as the TiltBridge, navigate to http://tiltbridge.local/ (replace tiltbridge in this URL with the mDNS name you set during initial setup)
#. Click ``Cloud Targets`` from the menu on the left and choose ``Brewfather``
#. In the ``Stream Key`` field paste the string you copied earlier and click ``Update``

.. note:: The first data "push" will be attempted within 10 seconds of the key first being entered, but due to rate limits it may take up to 15 minutes for data to first appear in Brewfather.


Testing Brewfather
**********************

Once the Brewfather Stream key is provided, the TiltBridge will begin transmitting gravity data once every 15 minutes.
Following the first data transmission, you can easily check in Brewfather to see if the data was received.

#. Go to `Brewfather`_ and log in to your account
#. Click the ``Devices`` option in the menu on the left
#. All Tilt devices should appear in the list as ``Custom Stream`` devices and will be identified by their color

.. note:: Per Brewfather's guidelines, data is only pushed once every 15 minutes.


Setting up TiltBridge for Grainfather
-------------------------------------

TiltBridge is designed to allow for data to be pushed to `Grainfather`_. This functionality was helpfully added by
contributors to the project on `GitHub`_ and - while not officially supported by the TiltBridge author -- has been
reported to work as of the latest release.


#. Go to `Grainfather`_ and log in to your account
#. Click the ``Equipment`` option in the menu on the left
#. Under the ``Fermentation Tracking`` section, click the ``Add Fermentation Device`` button
#. Choose the color of the Tilt you want to track and click ``Save``
#. On the next screen - ``Using your Fermentation Device`` -- click the ``View Setup Instructions`` button
#. Look for the URL highlighted in the setup instructions, and copy it
#. On a device connected to the same network as the TiltBridge, navigate to http://tiltbridge.local/ (replace tiltbridge in this URL with the mDNS name you set during initial setup)
#. Click ``Cloud Targets`` from the menu on the left and choose ``Grainfather``
#. Paste the URL into the appropriate Tilt's input field, and click ``Update`` 


.. note:: Per Grainfather's guidelines, data is only pushed once every 15 minutes.



Setting up TiltBridge for Brewstatus
------------------------------------

TiltBridge sends readings to `Brewstatus`_ with a local timestamp. Set **Time Zone Offset** to the
current difference from UTC in whole hours. Adjust it when daylight saving time changes.

After connecting to WiFi, TiltBridge synchronizes its clock with ``time.google.com`` using SNTP.
If the first sync is delayed, TiltBridge continues scanning and sending to other targets. BrewStatus
receives the latest readings once the clock is set. If the serial log shows that TiltBridge is waiting
for SNTP, check that your network allows DNS lookups and outbound UDP traffic on port 123.

.. note:: If you use `Brewstatus`_ and would like to help write this documentation, please reach out!

.. todo:: Document Brewstatus configuration


Setting up TiltBridge for Taplist.io
------------------------------------

TiltBridge has built-in support for `Taplist.io`_. To use, follow these steps:

#. Log in to the Taplist.io Dashboard.
#. Visit :menuselection:`Account --> Integrations --> Tilt Hydrometer`
#. Create a new Tilt integration and copy the webhook URL.
#. Paste the URL into TiltBridge settings.



Setting up TiltBridge for Home Assistant (without MQTT)
-------------------------------------------------------

TiltBridge has a `Home Assistant integration`_ that reads your Tilts directly over your local network. It doesn't need an
MQTT broker, and nothing has to be configured on the TiltBridge.

#. In HACS, open the menu in the top right, choose "Custom repositories", and add
   ``https://github.com/thorrak/tiltbridge_home_assistant`` with the type "Integration"
#. Search for TiltBridge in HACS, download it, and restart Home Assistant
#. Under Settings > Devices & services, add the TiltBridge that has been discovered. If it isn't listed, choose
   "Add integration", search for TiltBridge, and enter its address

If you don't use HACS, the integration's page explains how to install it manually.

Use either this or MQTT, not both, or each Tilt will appear in Home Assistant twice.

.. _Home Assistant integration: https://github.com/thorrak/tiltbridge_home_assistant


Setting up TiltBridge for Home Assistant/MQTT
---------------------------------------------

TiltBridge is designed to allow for data to be pushed to Home Assistant via MQTT.


#. Follow :doc:`initial_setup` to flash your ESP32.

#. Configure TiltBridge to upload to your favourite cloud provider
#. Verify your Home Assistant installation is configured for MQTT (either via the Add-On or an independent MQTT broker)
#. If desired, add a new user for tiltbridge to MQTT Broker configuration. Avoid generating a long password.
#. In http://tiltbridge.local/ , configure IP of MQTT broker, user and password details. Configure MQTT Topic to be `tiltbridge`,
   which will result inthe MQTT topic(s)0 of `tiltbridge/tilt_$colour` for your Tilt device(s)
#. TiltBridge will now be auto-discovered and can be automatically configured in Home Assistant

If TiltBridge sees more than one Tilt of the same color, it adds each Tilt's MAC address to its topic and Home Assistant
device (for example `tiltbridge/tilt_Green_a1b2c3d4e5f6`) so that their readings stay separate. If the extra devices are
Tilt repeaters rather than separate Tilts, enable "Combine Tilts of the same color" in the TiltBridge settings instead.

TiltBridge also appears in Home Assistant as a device of its own, with a sensor showing whether it is connected. A Tilt's
sensors become unavailable when TiltBridge disconnects, or when no new readings arrive for three times the push interval
(and at least five minutes).

If you have more than one TiltBridge, give each a different mDNS ID. If more than one of them can see the same Tilt, or
Tilts of the same color, give each a different MQTT topic as well.
