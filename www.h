/*
 *  www.h
 */


const char index_html[] = R"rawliteral(
<!DOCTYPE HTML>
<html><head>   
<style>
body, input, select {
    font-size: 42px;
}

input, select {
    margin: 10px;
    border: 1px solid black;
}

button {
    background: #2f629c;
    color: white;
    border: none;
    border-radius: 5px;
    padding: 10px;
    margin: 5px 2px;
    font-weight: 600;
    font-size: 42px;
}

div#irSendLinks button {
    height: 3em;
}

div#message_log {
    height: 200px;
    overflow-y: scroll;
    font-size: 24px;
    position: fixed;
    bottom: 0;
    right: 0;
    left: 0;
    background: white;
    z-index: 99;
    padding-bottom: 50px;
}

#message_log .msg {
    margin: 2px 0;
}
.message_log_spacer {
    height: 150px;
}

/* HTML: <div class="loader"></div> */
.loader {
  display: inline-grid;
}
.loader:before,
.loader:after {
  content: "";
  grid-area: 1/1;
  height: 30px;
  aspect-ratio: 6;
  --c: #0000 64%,#FFF 66% 98%,#0000 101%;
  background:
    radial-gradient(35% 146% at 50% 159%,var(--c)) 0 0,
    radial-gradient(35% 146% at 50% -59%,var(--c)) 25% 100%;
  background-size: calc(100%/3) 50%;
  background-repeat: repeat-x;
  -webkit-mask: repeating-linear-gradient(90deg,#FFF 0 15%,#0000 0 50%) 0 0/200%;
  animation: l8 .8s infinite linear;
}
.loader:after {
  scale: -1;
}
@keyframes l8{
  to {-webkit-mask-position:-100% 0}
}


</style>
<script>
var irSlots = [];

    function armIR(){
        var slot = document.getElementById("slot").value;
        var name = document.getElementById("name").value;

        delete irSlots[slot];

        const xhttp = new XMLHttpRequest();
        xhttp.onload = function() {
            processResponse(this.responseText);

            if (this.status == 200){
                addMessage("Arming slot " + slot);
                document.getElementById("arm").style.display = "none";
                document.getElementById("arming").style.display = "inline-block";
                testSlotUpdated(slot, 10, function(){
                    document.getElementById("arm").style.display = "inline-block";
                    document.getElementById("arming").style.display = "none";
                    addMessage("Succesfully updated IR command at slot " + slot);
                }, function(){
                    document.getElementById("arm").style.display = "inline-block";
                    document.getElementById("arming").style.display = "none";
                    addMessage("Failed to arm IR slot " + slot + " within a reasonable time frame");
                },);
            } else {
                addMessage("Request to arm was not succesful. Returned status " + slot);
            }
        }
        xhttp.open("GET", "/armIR?slot=" + slot + "&name=" + name);
        xhttp.send();
    }

    function manuallySetIR(){
        var slot = document.getElementById("slot").value;
        var name = document.getElementById("name").value;
        var protocol = document.getElementById("protocol").value;
        var address = document.getElementById("address").value;
        var command = document.getElementById("command").value;
        var flags = document.getElementById("flags").value;

        delete irSlots[slot];

        const xhttp = new XMLHttpRequest();
        xhttp.onload = function() {
            processResponse(this.responseText);

            if (this.status == 200){
                addMessage("Setting command at slot " + slot);
                testSlotUpdated(slot, 2, function(){
                    addMessage("Succesfully set IR command at slot " + slot);
                }, function(){
                    addMessage("Failed to set IR command at slot " + slot);
                });
            } else {
                addMessage("Request to setIR command was not succesful. Returned status " + slot);
            }
        }
        xhttp.open("GET", "/manSetIR?slot=" + slot + "&name=" + name + "&p=" + protocol + "&a=" + address + "&c=" + command + "&f=" + flags);
        xhttp.send();
    }

    function sendIR(slot){
        const xhttp = new XMLHttpRequest();
        xhttp.onload = function() {
            addMessage("Send ir slot " + slot + " result: " + this.status);
        }
        xhttp.open("GET", "/send?s=" + slot);
        xhttp.send();
    }

    function testSlotUpdated(slot, slotAttempts, onSuccess, onFailure){
        if (irSlots[slot]) {
            onSuccess();
        } else if (slotAttempts < 1) {
            onFailure();
        } else {
            const xhttp = new XMLHttpRequest();
            xhttp.onload = function() {
                processResponse(this.responseText);
            }
            xhttp.open("GET", "/irList");
            xhttp.send();
            setTimeout(testSlotUpdated, 500, slot, slotAttempts - 1, onSuccess, onFailure);
        }
    }

    function clearSlot(){
            var slot = document.getElementById("slot").value;
            const xhttp = new XMLHttpRequest();
            xhttp.onload = function() {
                processResponse(this.responseText);
            }
            xhttp.open("GET", "/clear?s=" + slot);
            xhttp.send();
    }

    function showIP(){
            const xhttp = new XMLHttpRequest();
            xhttp.onload = function() {
                processResponse(this.responseText);
            }
            xhttp.open("GET", "/showip");
            xhttp.send();
    }

    function reloadJSONIR(){
            const xhttp = new XMLHttpRequest();
            xhttp.onload = function() {
                processResponse(this.responseText);
            }
            xhttp.open("GET", "/irList");
            xhttp.send();
    }

    function refreshIRSendLinks(){
        document.getElementById('irSendLinks').innerHTML = "";
        var len = Object.keys(irSlots).length;
        for (var i = 0; i < len; i++){
            var key = Object.keys(irSlots)[i];
            document.getElementById('irSendLinks').innerHTML = document.getElementById('irSendLinks').innerHTML + '\n<button onclick="sendIR(' + key + ')">Send IR ' + key + ": " + irSlots[key].nickname + "</button>";
        }
    }

    function setNet(){
        var ssid = document.getElementById("ssid").value;
        var pass = document.getElementById("pass").value;
        if (!ssid || !pass)
                return;
        const xhttp = new XMLHttpRequest();
        xhttp.onload = function() {
            processResponse(this.responseText);
        }
        xhttp.open("GET", "/setNet?ssid=" + encodeURIComponent(ssid) + "&pass=" + encodeURIComponent(pass));
        xhttp.send();
    }

    function killAP(){
        const xhttp = new XMLHttpRequest();
        xhttp.onload = function() {
            processResponse(this.responseText);
        }
        xhttp.open("GET", "/killAP");
        xhttp.send();
    }

    function updateIRInfoBoxes() {
        irSlot = irSlots[document.getElementById("slot").value];

        document.getElementById("name").value = irSlot && irSlot.nickname ? irSlot.nickname : "";
        document.getElementById("protocol").value = irSlot && irSlot.protocol ? irSlot.protocol : "";
        document.getElementById("address").value = irSlot && irSlot.address ? irSlot.address : "";
        document.getElementById("command").value = irSlot && irSlot.command ? irSlot.command : "";
        document.getElementById("flags").value = irSlot && irSlot.flags ? irSlot.flags : "";
        
    }

    function addMessage(message){
            document.getElementById("message_log").innerHTML = "<p class=\"msg\">" + message + "</p>\n"
                                                                 + document.getElementById("message_log").innerHTML;
    }

    function processResponse(responseText){
        var json = JSON.parse(responseText);

        if (json.irSlots) {
            irSlots = json.irSlots;
            // document.getElementById("irSlotsJSON").innerHTML = "<p>JSON:</p>";//JSON.stringify(irSlots);
            // document.getElementById("irSlotsJSON").appendChild(renderjson.set_show_to_level(1)(irSlots))
            updateIRInfoBoxes();    
            refreshIRSendLinks();
        }
        if (json.message){
            addMessage(json.message);
        }

    }

    document.addEventListener('DOMContentLoaded', reloadJSONIR);

    document.addEventListener('DOMContentLoaded', function(){
        document.getElementById("slot").addEventListener("change", updateIRInfoBoxes);
        updateIRInfoBoxes();
    });



</script>
</head>
<body>
    <div id="irSendLinks"></div>
    <label for="slot">Slot: </label>
    <select id="slot" name="s">
        <option value="1">1</option>
        <option value="2">2</option>
        <option value="3">3</option>
        <option value="4">4</option>
        <option value="5">5</option>
        <option value="6">6</option>
        <option value="7">7</option>
        <option value="8">8</option>
        <option value="9">9</option>
    </select>
    <br>
    <label for="name">Name: </label>
    <input id="name" name="n" type="text" autocomplete="off" style="font-size: 42px;">
    <br>
    <label for="protocol">Protocol: </label>
    <input id="protocol" name="p" type="text" autocomplete="off" style="font-size: 42px;">
    <br>
    <label for="address">Address: </label>
    <input id="address" name="a" type="text" autocomplete="off" style="font-size: 42px;">
    <br>
    <label for="command">Command: </label>
    <input id="command" name="c" type="text" autocomplete="off" style="font-size: 42px;">
    <br>
    <label for="flags">Flags: </label>
    <input id="flags" name="f" type="text" autocomplete="off" style="font-size: 42px;">
    <br>
    <button id="arm" onclick="armIR()">Arm IR</button>
    <button id="arming" style="display:none">Waiting for IR<span class="loader"></span></button>
    <button type="button" onclick="clearSlot()">Clear Slot</button>
    <button type="button" onclick="showIP()">Show IPs</button>
    <button type="button" onclick="reloadJSONIR()">Refresh Slots</button>
    <button type="button" onclick="manuallySetIR()">Manually set IR</button>
    <div id="setNet">
        <label for="name">Network: </label>
        <input id="ssid" name="ssid" type="text" autocomplete="off" style="font-size: 42px;">
        <br>
        <label for="protocol">Password: </label>
        <input id="pass" name="pass" type="password" autocomplete="off" style="font-size: 42px;">
        <br/>
        <button onclick="setNet()">Set Network</button>
        <br>
        <br>
        <button onclick="killAP()">Kill Access Point</button>
    </div>
    <div class="message_log_spacer"></div>
    <div id="message_log"></div>
</body>
</html>
)rawliteral";