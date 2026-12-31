---
title: Ichor
searchTitle: "Ichor: Tauri's application layer, in Blood"
description: Build one app in Blood for macOS, Windows, Linux, iOS and Android, with Tauri's commands, capabilities and events.
full: true
---

<div class="ic-land">
<section class="ic-hero">
<canvas class="ic-ink" aria-hidden="true"></canvas>
<nav class="ic-nav" aria-label="Site">
<a class="ic-brand" href="/"><img src="/favicon.svg" alt="" width="26" height="26">Ichor</a>
<a href="/docs/">Docs</a>
<a href="/docs/from-tauri/">From Tauri</a>
<a href="https://github.com/Spartan-Game-Studios/ichor-framework">GitHub</a>
</nav>
<div class="ic-lead">
<p class="ic-title">Native apps with the blood of the gods</p>
<p>Ichor ports Tauri’s application layer to the Blood language. Write your app once, with commands, capabilities and events, and build it for macOS, Windows, Linux, iOS and Android.</p>
<div class="ic-actions"><a class="ic-gold" href="/docs/quick-start/">Make an app</a><a class="ic-line" href="/docs/from-tauri/">Coming from Tauri</a></div>
</div>
</section>
<section class="ic-band ic-split">
<div>
<h2 id="permission">A window has to ask</h2>
<p>Every command goes through the capabilities in <code>ichor.json</code>. What is not allowed there is refused, and the refusal names the permission that is missing.</p>
<p>Change the permissions, then press a button.</p>
<p><a href="/docs/concepts/capabilities/">How capabilities work</a></p>
</div>
<div class="ic-demo">
<fieldset><legend>Permissions of the window “main”</legend>
<label><input type="checkbox" value="allow-greet" checked><code>allow-greet</code></label>
<label><input type="checkbox" value="allow-open-vault"><code>allow-open-vault</code></label>
</fieldset>
<div class="ic-window">
<div class="ic-buttons"><button type="button" class="ic-gold" data-command="greet" data-answer="Hello, Hermes. Greeted from Blood.">Greet</button><button type="button" class="ic-blood" data-command="open-vault" data-answer="The vault is open.">Open the vault</button></div>
<output data-ok="false">window main does not have the permission allow-open-vault</output>
</div>
</div>
</section>
<section class="ic-band ic-deep">
<h2 id="screens">One codebase, drawn natively</h2>
<p>These are the same example app. There is no webview: the window is Blood too, with SerumUI components in Ichor’s gold and blood.</p>
<div class="ic-shots">
<figure><img src="/img/macos.png" alt="The Ichor example in a macOS window" width="739" height="900" loading="lazy"><figcaption>macOS</figcaption></figure>
<figure><img src="/img/ios.png" alt="The Ichor example on an iPhone, greeting Hermes" width="450" height="620" loading="lazy"><figcaption>iOS Simulator</figcaption></figure>
<figure><img src="/img/android.png" alt="The Ichor example on Android, greeting Hermes" width="450" height="620" loading="lazy"><figcaption>Android emulator</figcaption></figure>
</div>
<p>It also builds and starts on Linux and Windows. <a href="/docs/status/">See what has been tested</a></p>
</section>
<section class="ic-band ic-split">
<div>
<h2 id="start">From nothing to a window</h2>
<p>With Blood and the <code>ichor</code> command line installed, this makes an app, runs it, and bundles it.</p>
<div class="ic-actions"><a class="ic-gold" href="/docs/quick-start/">Read the quick start</a></div>
</div>
<pre class="ic-term"><code>ichor new olympus
cd olympus
blood pkg lock
ichor dev
ichor build --release</code></pre>
</section>
<footer class="ic-foot">
<p>Open source under MIT or Apache-2.0. Not affiliated with the Tauri project.</p>
<p>The ink storm is from the home page of <a href="https://blood-lang.org/">Blood</a>.</p>
</footer>
</div>
<script defer src="/lander.js" data-bd-page></script>
