/*
	Hosts the RmlUi sandbox in a web page. The page provides a container element with a definite size, the sandbox
	fills the container and follows its size.

		import { startSandbox } from './sandbox.js';
		startSandbox(document.getElementById('sandbox'));

	A page can also host several viewers, which only show a given document without the sandbox interface. Each viewer
	reports the height of its document, so that the page can fit the container to it.

		startSandbox(container, { viewer: true, document: { rml, rcss }, onDocumentHeight: (height) => {} });

	The document takes the same fields as in links, see 'sandbox_link.js'.

	The licenses page is expected to be located next to this file, use the 'licensesUrl' option if it is placed elsewhere.

	Returns null if the sandbox could not be started. The 'onStopped' callback is called if it later stops due to an error.
	In both cases, the reason is also shown in place of the sandbox.

	The page side of the web bridge, see 'SandboxWeb.cpp' for the module side.
*/

import { decodeDocument, decodeExample, encodeDocument, encodeExample } from './sandbox_link.js';

const moduleUrl = new URL('./rmlui_sample_sandbox.js', import.meta.url);
const storagePrefix = 'rmlui-sandbox/';
const maxFileSize = 4 * 1024 * 1024;

const style = `
.rmlui-sandbox { position: relative; width: 100%; height: 100%; overflow: hidden; background: #222; }
.rmlui-sandbox > canvas { display: block; width: 100%; height: 100%; outline: none; }
.rmlui-sandbox-clipboard { position: absolute; left: 0; top: 0; width: 1px; height: 1px; padding: 0; border: 0; opacity: 0; resize: none; }
.rmlui-sandbox-overlay {
	position: absolute; inset: 0; display: flex; flex-direction: column; align-items: center; justify-content: center;
	gap: 14px; padding: 20px; background: #222; color: #ddd; font: 15px/1.5 sans-serif; text-align: center;
}
.rmlui-sandbox-overlay[hidden] { display: none; }
.rmlui-sandbox-progress { width: 260px; max-width: 60%; height: 4px; border-radius: 2px; background: #444; overflow: hidden; }
.rmlui-sandbox-progress > div { width: 0; height: 100%; background: #e8c070; transition: width 0.2s; }
.rmlui-sandbox.error .rmlui-sandbox-progress { display: none; }
.rmlui-sandbox.error .rmlui-sandbox-message { color: #f99; }
.rmlui-sandbox.dragging::after {
	content: 'Drop RML or RCSS files to load them'; position: absolute; inset: 0; display: flex; align-items: center;
	justify-content: center; background: #0008; color: #fff; font: bold 20px sans-serif;
	outline: 3px dashed #e8c070; outline-offset: -12px; pointer-events: none;
}
.rmlui-sandbox.viewer, .rmlui-sandbox.viewer .rmlui-sandbox-overlay { background: #fff; }
.rmlui-sandbox.viewer .rmlui-sandbox-overlay { gap: 8px; padding: 8px; color: #888; font-size: 13px; }
.rmlui-sandbox.viewer .rmlui-sandbox-progress { background: #e4e4e4; }
.rmlui-sandbox.viewer.error .rmlui-sandbox-message { color: #b33; }
`;

let sandboxCount = 0;

function createElements(container, viewer) {
	if (!document.getElementById('rmlui-sandbox-style')) {
		const styleElement = document.createElement('style');
		styleElement.id = 'rmlui-sandbox-style';
		styleElement.textContent = style;
		document.head.append(styleElement);
	}

	const root = document.createElement('div');
	root.className = viewer ? 'rmlui-sandbox viewer' : 'rmlui-sandbox';

	// The module finds its canvas by this id.
	const canvas = document.createElement('canvas');
	canvas.id = `rmlui-sandbox-canvas-${++sandboxCount}`;
	// The sandbox captures the tab key, so leave viewers out of keyboard navigation to avoid trapping it there.
	canvas.tabIndex = viewer ? -1 : 0;
	canvas.setAttribute('role', viewer ? 'img' : 'application');
	canvas.setAttribute('aria-label', viewer ? 'Document rendered by RmlUi' : 'RmlUi sandbox');

	const overlay = document.createElement('div');
	overlay.className = 'rmlui-sandbox-overlay';
	const message = document.createElement('div');
	message.className = 'rmlui-sandbox-message';
	message.textContent = viewer ? 'Loading...' : 'Loading the RmlUi sandbox...';
	const progress = document.createElement('div');
	progress.className = 'rmlui-sandbox-progress';
	const progressBar = document.createElement('div');
	progress.append(progressBar);
	overlay.append(message, progress);

	const clipboardProxy = document.createElement('textarea');
	clipboardProxy.className = 'rmlui-sandbox-clipboard';
	clipboardProxy.tabIndex = -1;
	clipboardProxy.setAttribute('aria-hidden', 'true');

	const fileInput = document.createElement('input');
	fileInput.type = 'file';
	fileInput.multiple = true;
	fileInput.accept = '.rml,.rcss,.html,.css,.txt';
	fileInput.hidden = true;

	root.append(canvas, clipboardProxy, overlay, fileInput);
	container.replaceChildren(root);

	return { root, canvas, overlay, message, progressBar, clipboardProxy, fileInput };
}

let webGL2Supported = null;

function isWebGL2Supported() {
	if (webGL2Supported === null) {
		const context = document.createElement('canvas').getContext('webgl2');
		webGL2Supported = !!context;
		// Browsers limit the number of active contexts, so don't wait for this one to be garbage collected.
		context?.getExtension('WEBGL_lose_context')?.loseContext();
	}
	return webGL2Supported;
}

// The module files are downloaded and compiled once, and shared by all sandboxes on the page.
let moduleFiles = null;
const downloadListeners = new Set();

function loadModuleFiles() {
	const progress = new Map();
	const reportProgress = () => {
		let loaded = 0;
		let total = 0;
		for (const file of progress.values()) {
			loaded += file.loaded;
			total += file.total;
		}
		downloadListeners.forEach((listener) => listener(loaded, total));
	};

	const download = async (name) => {
		const response = await fetch(new URL(name, moduleUrl));
		if (!response.ok)
			throw new Error(`Could not download '${name}' (${response.status}).`);
		const file = { loaded: 0, total: Number(response.headers.get('Content-Length')) || 0 };
		progress.set(name, file);
		const body = response.body.pipeThrough(
			new TransformStream({
				transform(chunk, controller) {
					file.loaded += chunk.length;
					reportProgress();
					controller.enqueue(chunk);
				},
			}),
		);
		return new Response(body, { headers: response.headers });
	};

	const compile = async (response) => {
		// Streaming compilation requires the correct content type, which some servers don't provide.
		if (response.headers.get('Content-Type')?.startsWith('application/wasm'))
			return WebAssembly.compileStreaming(response);
		return WebAssembly.compile(await response.arrayBuffer());
	};

	moduleFiles ??= Promise.all([
		download('rmlui_sample_sandbox.wasm').then(compile),
		download('rmlui_sample_sandbox.data').then((response) => response.arrayBuffer()),
	])
		.then(([wasm, data]) => ({ wasm, data }))
		.catch((error) => {
			// Let a later sandbox try again.
			moduleFiles = null;
			throw error;
		});
	return moduleFiles;
}

// Keyboard layouts without latin letters perform shortcuts by the position of the key.
function getShortcutKey(event) {
	const key = (event.key ?? '').toLowerCase();
	const isLatin = key.charCodeAt(0) < 128;
	return isLatin ? key : (event.code ?? '').replace(/^Key/, '').toLowerCase();
}

function getClipboardAction(event) {
	if (!(event.ctrlKey || event.metaKey) || event.altKey || event.shiftKey)
		return null;
	return { c: 'copy', x: 'cut', v: 'paste' }[getShortcutKey(event)] ?? null;
}

// Keyboard shortcuts that are left to the browser, instead of being captured by the sandbox.
function isBrowserShortcut(event) {
	const key = getShortcutKey(event);
	if ((event.ctrlKey || event.metaKey) && ['+', '-', '=', '0', 'r', 'l'].includes(key))
		return true;
	return ['f5', 'f11', 'f12'].includes(key);
}

export async function startSandbox(
	container,
	{
		viewer = false,
		document: viewerDocument = null,
		licensesUrl = new URL('./licenses.html', import.meta.url),
		onDocumentHeight = null,
		onStopped = null,
	} = {},
) {
	const elements = createElements(container, viewer);
	const { root, canvas, overlay, message, progressBar, clipboardProxy, fileInput } = elements;

	const showError = (text) => {
		root.classList.add('error');
		message.textContent = text;
		overlay.hidden = false;
		return null;
	};

	if (location.protocol === 'file:')
		return showError('The sandbox must be served by a web server, it cannot be opened directly from the file system.');
	if (!isWebGL2Supported())
		return showError('The sandbox requires WebGL 2, which is not available in this browser.');

	let module = null;
	let stopped = false;

	const stop = (reason) => {
		if (stopped)
			return;
		stopped = true;
		showError(`The sandbox has stopped due to an error. Reload the page to restart it. (${reason})`);
		onStopped?.();
	};

	// Calls a function exported by the module, converting any string arguments.
	const call = (name, ...args) => {
		if (stopped)
			return undefined;
		const pointers = [];
		const convertedArgs = args.map((arg) => {
			if (typeof arg !== 'string')
				return arg;
			const pointer = module.stringToNewUTF8(arg);
			pointers.push(pointer);
			return pointer;
		});
		try {
			return module['_' + name](...convertedArgs);
		} catch (error) {
			console.error(error);
			stop(error?.message ?? error);
			return undefined;
		} finally {
			if (!stopped)
				pointers.forEach((pointer) => module._free(pointer));
		}
	};
	const showStatus = (text, error = false) => call('sandbox_web_show_status', text, error ? 1 : 0);
	const loadDocument = ({ rml, rcss, overrideFontFamily = true, activeThemes = '', dpRatio = '' }) =>
		call('sandbox_web_receive_shared_document', rml, rcss ?? 0, overrideFontFamily ? 1 : 0, activeThemes, dpRatio);

	const loadFiles = async (files) => {
		for (const file of files) {
			if (file.size > maxFileSize) {
				showStatus(`The file '${file.name}' is too large.`, true);
				continue;
			}
			try {
				call('sandbox_web_receive_file', file.name, await file.text());
			} catch (error) {
				// Such as when dropping a folder.
				console.error(error);
				showStatus(`Could not read '${file.name}'.`, true);
			}
		}
	};

	const decodeLink = async () => {
		try {
			const example = decodeExample(location.hash);
			return example ? { example } : await decodeDocument(location.hash);
		} catch (error) {
			console.error('Invalid sandbox link:', error);
			return { error };
		}
	};

	const removeLinkFromAddressBar = () => history.replaceState(null, '', location.pathname + location.search);
	// Set when a link was added to the address bar for sharing.
	let hasLinkInAddressBar = false;

	const shareLink = async (hash) => {
		const url = new URL(location.href);
		url.hash = hash;
		try {
			await navigator.clipboard.writeText(url.href);
			showStatus('Copied link to the clipboard.');
		} catch {
			// The link remains available from the address bar.
			history.replaceState(null, '', url);
			hasLinkInAddressBar = true;
			showStatus('Added the link to the address bar.');
		}
	};

	const host = {
		viewer,
		storageGet(key) {
			try {
				return localStorage.getItem(storagePrefix + key);
			} catch {
				return null;
			}
		},
		storageSet(key, value) {
			// The link would otherwise replace any later edits when reloading the page.
			if (hasLinkInAddressBar && host.storageGet(key) !== value) {
				hasLinkInAddressBar = false;
				removeLinkFromAddressBar();
			}
			try {
				localStorage.setItem(storagePrefix + key, value);
			} catch {
				// Storage may be full or disabled, in which case we simply don't persist the sandbox state.
			}
		},
		storageRemove(key) {
			try {
				localStorage.removeItem(storagePrefix + key);
			} catch {
				// See above.
			}
		},
		writeClipboard(text) {
			navigator.clipboard?.writeText(text).catch((error) => console.warn('Could not write to the clipboard:', error));
		},
		readClipboard() {
			if (!navigator.clipboard?.readText)
				return showStatus('The browser does not allow reading the clipboard, paste into a text field instead.', true);
			navigator.clipboard.readText().then(
				(text) => call('sandbox_web_receive_clipboard_text', text),
				() => showStatus('Clipboard access was denied, paste into a text field instead.', true),
			);
		},
		openFile() {
			fileInput.click();
		},
		async shareDocument(doc) {
			let hash;
			try {
				hash = await encodeDocument(doc);
			} catch (error) {
				console.error(error);
				return showStatus('Could not create the link, it is not supported by this browser.', true);
			}
			await shareLink(hash);
		},
		shareExample(name) {
			shareLink(encodeExample(name));
		},
		openLicenses() {
			if (!window.open(licensesUrl))
				showStatus('The browser blocked the licenses page from opening.', true);
		},
		setDocumentHeight(height) {
			onDocumentHeight?.(height);
		},
	};
	if (viewer) {
		// Viewers must not affect the state of the full sandbox.
		Object.assign(host, { storageGet: () => null, storageSet() {}, storageRemove() {} });
	}

	const initialLink = viewer ? null : await decodeLink();

	// The module sets the page title to the name of its window.
	const title = document.title;

	const showProgress = (loaded, total) => {
		if (total > 0)
			progressBar.style.width = `${Math.min(100, (100 * loaded) / total)}%`;
	};
	downloadListeners.add(showProgress);

	try {
		const [{ default: createModule }, files] = await Promise.all([import(moduleUrl.href), loadModuleFiles()]);
		module = await new Promise((resolve, reject) => {
			createModule({
				canvas,
				sandboxHost: host,
				// Load any other module files from next to this script, also when the page is located elsewhere.
				locateFile: (path) => new URL(path, moduleUrl).href,
				instantiateWasm(imports, receiveInstance) {
					// The module never completes if this fails, so reject here instead of relying on its own promise.
					WebAssembly.instantiate(files.wasm, imports).then(receiveInstance).catch(reject);
					return {};
				},
				// Each sandbox needs its own copy of the data, since its file system refers directly to it.
				getPreloadedPackage: () => files.data.slice(0),
				onAbort: stop,
			}).then(resolve, reject);
		});
	} catch (error) {
		console.error(error);
		return showError(`Failed to load the sandbox. ${error?.message ?? error}`);
	} finally {
		downloadListeners.delete(showProgress);
		document.title = title;
	}

	if (stopped)
		return null;
	overlay.hidden = true;

	canvas.addEventListener('webglcontextlost', () => {
		call('sandbox_web_set_visible', 0);
		stop('Lost the graphics context');
	});
	// The module does not report errors that interrupt its main loop. Check if we were the source of this one, it may also
	// come from another sandbox, or from the page itself.
	window.addEventListener('error', (event) => {
		if (call('sandbox_web_is_in_frame'))
			stop(event.message);
	});

	if (viewer) {
		if (viewerDocument)
			loadDocument(viewerDocument);
	} else {
		// Links take precedence over the stored state. Remove them from the address bar afterwards, so that any further
		// edits are preserved when reloading the page.
		const consumeLink = (link) => {
			if (!link)
				return;
			if (link.error)
				showStatus('The sandbox link is invalid.', true);
			else if (link.example)
				call('sandbox_web_receive_shared_example', link.example);
			else
				loadDocument(link);
			removeLinkFromAddressBar();
		};
		consumeLink(initialLink);
		window.addEventListener('hashchange', async () => consumeLink(await decodeLink()));
	}

	// Keyboard input is only captured while the canvas has focus, see SandboxWeb::PreInitialize().
	canvas.addEventListener('pointerdown', () => canvas.focus({ preventScroll: true }));
	canvas.addEventListener('contextmenu', (event) => event.preventDefault());
	// SDL receives text from the keypress event, but leaves its default action, which can scroll the page.
	canvas.addEventListener('keypress', (event) => event.preventDefault());
	// SDL disables all touch gestures on the canvas, let viewers scroll the page.
	if (viewer)
		canvas.style.touchAction = 'pan-y pinch-zoom';
	// Don't take focus from anything that the user has moved on to while loading.
	if (!viewer && (!document.activeElement || document.activeElement === document.body))
		canvas.focus({ preventScroll: true });

	// Handle the mouse wheel ourselves, SDL always prevents the page from scrolling. Viewers leave the wheel to the page when
	// they have no use for it. The full sandbox never does, since that could navigate away from the page by swiping.
	root.addEventListener(
		'wheel',
		(event) => {
			event.stopPropagation();
			// Leave zooming to the browser. The event is not cancelable when the page is already being scrolled.
			if (event.ctrlKey || !event.cancelable || stopped)
				return;
			const { deltaMode, deltaX, deltaY, shiftKey, altKey, metaKey } = event;
			const stepsPerUnit = [1 / 100, 1 / 3, 80][deltaMode]; // Pixels, lines, and pages. Same steps as SDL.
			const consumed = call('sandbox_web_mouse_wheel', deltaX * stepsPerUnit, deltaY * stepsPerUnit, shiftKey, altKey, metaKey);
			if (consumed || !viewer)
				event.preventDefault();
		},
		{ capture: true, passive: false },
	);

	// The module pauses while it is idle, wake it up on any input that it may need to respond to.
	const wake = () => call('sandbox_web_wake');
	const inputEvents = [
		...['pointerdown', 'pointermove', 'pointerup', 'pointercancel', 'pointerover', 'pointerout', 'keydown', 'keyup'],
		...['touchstart', 'touchmove', 'touchend', 'touchcancel', 'focusin', 'focusout'],
	];
	for (const type of inputEvents)
		root.addEventListener(type, wake, { capture: true, passive: true });
	for (const type of ['focus', 'blur', 'pointerup'])
		window.addEventListener(type, wake, { passive: true });
	// SDL has already responded to the event at this point, which clears the canvas even if its size stays the same.
	window.addEventListener('resize', () => call('sandbox_web_redraw'));

	document.addEventListener('visibilitychange', () => call(document.hidden ? 'sandbox_web_save_changes' : 'sandbox_web_wake'));
	window.addEventListener('pagehide', () => call('sandbox_web_save_changes'));

	root.addEventListener('focusout', (event) => {
		if (!root.contains(event.relatedTarget))
			call('sandbox_web_release_keys');
	});

	// There is no need to update the sandbox while it is scrolled out of view.
	new IntersectionObserver((entries) => call('sandbox_web_set_visible', entries.at(-1).isIntersecting ? 1 : 0)).observe(root);

	// Browsers only perform clipboard shortcuts on editable elements, which the canvas is not. Instead, move focus to a
	// hidden text area so that the browser copies its selected text, or pastes into it. Focus is returned once the browser
	// has performed the action, which Firefox does in a later task than the key press.
	const returnFocus = () => {
		if (document.activeElement === clipboardProxy)
			canvas.focus({ preventScroll: true });
	};
	const handleClipboardShortcut = (action, event) => {
		if (action === 'paste') {
			clipboardProxy.value = '';
		} else {
			const textPointer = call('sandbox_web_copy', action === 'cut' ? 1 : 0);
			if (!textPointer) {
				event.preventDefault();
				return;
			}
			clipboardProxy.value = module.UTF8ToString(textPointer);
		}
		clipboardProxy.focus({ preventScroll: true });
		clipboardProxy.select();
	};
	const handleCopy = (event) => {
		event.preventDefault();
		event.clipboardData.setData('text/plain', clipboardProxy.value);
		returnFocus();
	};
	clipboardProxy.addEventListener('copy', handleCopy);
	clipboardProxy.addEventListener('cut', handleCopy);
	clipboardProxy.addEventListener('paste', (event) => {
		event.preventDefault();
		call('sandbox_web_paste', event.clipboardData.getData('text/plain'));
		returnFocus();
	});
	// Browsers can be configured not to fire clipboard events, then the text is pasted into the text area instead.
	clipboardProxy.addEventListener('input', (event) => {
		if (event.inputType !== 'insertFromPaste')
			return;
		call('sandbox_web_paste', clipboardProxy.value);
		returnFocus();
	});
	// Without a clipboard event, focus is returned when the key is released. Forward the release, otherwise SDL considers
	// the key to be held down.
	clipboardProxy.addEventListener('keyup', (event) => {
		returnFocus();
		const { key, code, location, ctrlKey, shiftKey, altKey, metaKey } = event;
		canvas.dispatchEvent(new KeyboardEvent('keyup', { key, code, location, ctrlKey, shiftKey, altKey, metaKey, bubbles: true }));
	});

	window.addEventListener(
		'keydown',
		(event) => {
			if (event.target !== canvas)
				return;
			const clipboardAction = getClipboardAction(event);
			if (clipboardAction) {
				event.stopImmediatePropagation();
				handleClipboardShortcut(clipboardAction, event);
			} else if (isBrowserShortcut(event)) {
				event.stopImmediatePropagation();
			} else if (['End', 'Home', 'PageDown', 'PageUp'].includes(event.key)) {
				// SDL leaves these to the browser during text input, which scrolls the page.
				event.preventDefault();
			}
		},
		true,
	);

	fileInput.addEventListener('change', async () => {
		await loadFiles(fileInput.files);
		fileInput.value = '';
		canvas.focus({ preventScroll: true });
	});

	// Handle file drops ourselves during the capture phase, they are otherwise consumed by SDL on the canvas. Viewers
	// don't accept any files.
	const hasFiles = (event) => event.dataTransfer?.types.includes('Files');
	root.addEventListener(
		'dragover',
		(event) => {
			if (viewer)
				return event.stopPropagation();
			if (!hasFiles(event))
				return;
			event.preventDefault();
			event.stopPropagation();
			root.classList.add('dragging');
		},
		true,
	);
	root.addEventListener('dragleave', () => root.classList.remove('dragging'), true);
	root.addEventListener(
		'drop',
		(event) => {
			if (viewer)
				return event.stopPropagation();
			root.classList.remove('dragging');
			if (!hasFiles(event))
				return;
			event.preventDefault();
			event.stopPropagation();
			loadFiles(event.dataTransfer.files);
		},
		true,
	);

	// SDL only checks the canvas size when the window is resized, also notify it when the container or the device pixel
	// ratio changes on its own.
	const notifyResize = () => window.dispatchEvent(new Event('resize'));
	new ResizeObserver(notifyResize).observe(canvas);
	const watchPixelRatio = () => {
		matchMedia(`(resolution: ${devicePixelRatio}dppx)`).addEventListener(
			'change',
			() => {
				notifyResize();
				watchPixelRatio();
			},
			{ once: true },
		);
	};
	watchPixelRatio();

	return module;
}
