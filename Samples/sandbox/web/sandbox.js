/*
	Hosts the RmlUi sandbox in a web page, see 'SandboxWeb.cpp' for the module side. The sandbox fills the given container:

		import { startSandbox } from './sandbox.js';
		startSandbox(document.getElementById('sandbox'));

	In preview mode, the sandbox only shows the given document, without its interface. See 'sandbox_link.js' for the
	document fields.

		startSandbox(container, { previewMode: true, document: { rml, rcss }, onDocumentHeight: (height) => {} });

	Returns null if the sandbox could not be started, the reason is then shown in its place.
*/

import { decodeDocument, decodeExample, encodeDocument, encodeExample } from './sandbox_link.js';

const moduleUrl = new URL('./rmlui_sample_sandbox.js', import.meta.url);
const storagePrefix = 'rmlui-sandbox/';
const maxFileSize = 4 * 1024 * 1024;
const sdlWheelStepsPerUnit = {
	[WheelEvent.DOM_DELTA_PIXEL]: 1 / 100,
	[WheelEvent.DOM_DELTA_LINE]: 1 / 3,
	[WheelEvent.DOM_DELTA_PAGE]: 80,
};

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
.rmlui-sandbox.preview-mode, .rmlui-sandbox.preview-mode .rmlui-sandbox-overlay { background: #fff; }
.rmlui-sandbox.preview-mode .rmlui-sandbox-overlay { gap: 8px; padding: 8px; color: #888; font-size: 13px; }
.rmlui-sandbox.preview-mode .rmlui-sandbox-progress { background: #e4e4e4; }
.rmlui-sandbox.preview-mode.error .rmlui-sandbox-message { color: #b33; }
`;

let sandboxCount = 0;

function createElements(container, previewMode) {
	if (!document.getElementById('rmlui-sandbox-style')) {
		const styleElement = document.createElement('style');
		styleElement.id = 'rmlui-sandbox-style';
		styleElement.textContent = style;
		document.head.append(styleElement);
	}

	const root = document.createElement('div');
	root.className = previewMode ? 'rmlui-sandbox preview-mode' : 'rmlui-sandbox';

	const canvas = document.createElement('canvas');
	canvas.id = `rmlui-sandbox-canvas-${++sandboxCount}`;
	// The sandbox captures the tab key, which would trap keyboard navigation in previews.
	canvas.tabIndex = previewMode ? -1 : 0;
	canvas.setAttribute('role', previewMode ? 'img' : 'application');
	canvas.setAttribute('aria-label', previewMode ? 'Document rendered by RmlUi' : 'RmlUi sandbox');

	const overlay = document.createElement('div');
	overlay.className = 'rmlui-sandbox-overlay';
	const message = document.createElement('div');
	message.className = 'rmlui-sandbox-message';
	message.textContent = previewMode ? 'Loading...' : 'Loading the RmlUi sandbox...';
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
		// Browsers limit the number of active contexts, don't wait for garbage collection.
		context?.getExtension('WEBGL_lose_context')?.loseContext();
	}
	return webGL2Supported;
}

let sharedModuleFiles = null;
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
		const supportsStreaming = response.headers.get('Content-Type')?.startsWith('application/wasm');
		return supportsStreaming ? WebAssembly.compileStreaming(response) : WebAssembly.compile(await response.arrayBuffer());
	};

	sharedModuleFiles ??= Promise.all([
		download('rmlui_sample_sandbox.wasm').then(compile),
		download('rmlui_sample_sandbox.data').then((response) => response.arrayBuffer()),
	])
		.then(([wasm, data]) => ({ wasm, data }))
		.catch((error) => {
			sharedModuleFiles = null;
			throw error;
		});
	return sharedModuleFiles;
}

function getShortcutKey(event) {
	const key = (event.key ?? '').toLowerCase();
	const physicalKey = (event.code ?? '').replace(/^Key/, '').toLowerCase();
	const isLatin = key.charCodeAt(0) < 128;
	return isLatin ? key : physicalKey;
}

function getClipboardAction(event) {
	if (!(event.ctrlKey || event.metaKey) || event.altKey || event.shiftKey)
		return null;
	return { c: 'copy', x: 'cut', v: 'paste' }[getShortcutKey(event)] ?? null;
}

function isBrowserShortcut(event) {
	const key = getShortcutKey(event);
	if ((event.ctrlKey || event.metaKey) && ['+', '-', '=', '0', 'r', 'l'].includes(key))
		return true;
	return ['f5', 'f11', 'f12'].includes(key);
}

export async function startSandbox(
	container,
	{
		previewMode = false,
		document: previewDocument = null,
		licensesUrl = new URL('./licenses.html', import.meta.url),
		onDocumentHeight = null,
		onStopped = null,
	} = {},
) {
	const elements = createElements(container, previewMode);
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
		call('sandbox_web_receive_linked_document', rml, rcss ?? 0, overrideFontFamily ? 1 : 0, activeThemes, dpRatio);

	const loadFiles = async (files) => {
		// Loading a complete document turns off the injected RCSS, so load style sheets last.
		const isStyleSheet = (file) => /\.r?css$/i.test(file.name);
		const sortedFiles = [...files].sort((a, b) => isStyleSheet(a) - isStyleSheet(b));

		for (const file of sortedFiles) {
			if (file.size > maxFileSize) {
				showStatus(`The file '${file.name}' is too large.`, true);
				continue;
			}
			try {
				call('sandbox_web_receive_file', file.name, await file.text());
			} catch (error) {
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

	// Links take precedence over the stored state, any later edits would otherwise be lost when reloading the page.
	const removeLinkFromAddressBar = () => history.replaceState(null, '', location.pathname + location.search);
	let hasLinkInAddressBar = false;

	const copyLink = async (hash) => {
		const url = new URL(location.href);
		url.hash = hash;
		try {
			await navigator.clipboard.writeText(url.href);
			showStatus('Copied link to the clipboard.');
		} catch {
			history.replaceState(null, '', url);
			hasLinkInAddressBar = true;
			showStatus('Added the link to the address bar.');
		}
	};

	const accessStorage = (action) => {
		if (previewMode)
			return null;
		try {
			return action(localStorage);
		} catch {
			return null; // Storage may be full or disabled.
		}
	};

	const host = {
		previewMode,
		storageGet(key) {
			return accessStorage((storage) => storage.getItem(storagePrefix + key));
		},
		storageSet(key, value) {
			if (hasLinkInAddressBar && host.storageGet(key) !== value) {
				hasLinkInAddressBar = false;
				removeLinkFromAddressBar();
			}
			accessStorage((storage) => storage.setItem(storagePrefix + key, value));
		},
		storageRemove(key) {
			accessStorage((storage) => storage.removeItem(storagePrefix + key));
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
		async copyDocumentLink(doc) {
			let hash;
			try {
				hash = await encodeDocument(doc);
			} catch (error) {
				console.error(error);
				return showStatus('Could not create the link, it is not supported by this browser.', true);
			}
			await copyLink(hash);
		},
		copyExampleLink(name) {
			copyLink(encodeExample(name));
		},
		openLicenses() {
			if (!window.open(licensesUrl))
				showStatus('The browser blocked the licenses page from opening.', true);
		},
		setDocumentHeight(height) {
			onDocumentHeight?.(height);
		},
	};

	const initialLink = previewMode ? null : await decodeLink();
	const titleBeforeLoading = document.title;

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
				locateFile: (path) => new URL(path, moduleUrl).href,
				instantiateWasm(imports, receiveInstance) {
					// The module's own promise never settles if this fails.
					WebAssembly.instantiate(files.wasm, imports).then(receiveInstance).catch(reject);
					return {};
				},
				// The file system of each module refers directly to its data, so it can't be shared.
				getPreloadedPackage: () => files.data.slice(0),
				onAbort: stop,
			}).then(resolve, reject);
		});
	} catch (error) {
		console.error(error);
		return showError(`Failed to load the sandbox. ${error?.message ?? error}`);
	} finally {
		downloadListeners.delete(showProgress);
		document.title = titleBeforeLoading;
	}

	if (stopped)
		return null;
	overlay.hidden = true;

	canvas.addEventListener('webglcontextlost', () => {
		call('sandbox_web_set_visible', 0);
		stop('Lost the graphics context');
	});
	// Errors in the main loop are only reported to the window, together with those from the page and any other sandboxes.
	window.addEventListener('error', (event) => {
		const frameWasInterrupted = call('sandbox_web_is_in_frame');
		if (frameWasInterrupted)
			stop(event.message);
	});

	if (previewMode) {
		if (previewDocument)
			loadDocument(previewDocument);
	} else {
		const consumeLink = (link) => {
			if (!link)
				return;
			if (link.error)
				showStatus('The sandbox link is invalid.', true);
			else if (link.example)
				call('sandbox_web_receive_linked_example', link.example);
			else
				loadDocument(link);
			removeLinkFromAddressBar();
		};
		consumeLink(initialLink);
		window.addEventListener('hashchange', async () => consumeLink(await decodeLink()));
	}

	canvas.addEventListener('pointerdown', () => canvas.focus({ preventScroll: true }));
	canvas.addEventListener('contextmenu', (event) => event.preventDefault());
	// SDL leaves the default action of this event, which can scroll the page.
	canvas.addEventListener('keypress', (event) => event.preventDefault());
	if (previewMode)
		canvas.style.touchAction = 'pan-y pinch-zoom';
	const isFocusElsewhere = document.activeElement && document.activeElement !== document.body;
	if (!previewMode && !isFocusElsewhere)
		canvas.focus({ preventScroll: true });

	// SDL always prevents the page from scrolling, so handle the mouse wheel ourselves.
	root.addEventListener(
		'wheel',
		(event) => {
			event.stopPropagation();
			const isZooming = event.ctrlKey;
			const isPageScrolling = !event.cancelable;
			if (isZooming || isPageScrolling || stopped)
				return;
			const { deltaMode, deltaX, deltaY, shiftKey, altKey, metaKey } = event;
			const stepsPerUnit = sdlWheelStepsPerUnit[deltaMode];
			const consumed = call('sandbox_web_mouse_wheel', deltaX * stepsPerUnit, deltaY * stepsPerUnit, shiftKey, altKey, metaKey);
			// Never leave the wheel to the page in the full sandbox, swiping could navigate away from it.
			if (consumed || !previewMode)
				event.preventDefault();
		},
		{ capture: true, passive: false },
	);

	const wake = () => call('sandbox_web_wake');
	const inputEvents = [
		...['pointerdown', 'pointermove', 'pointerup', 'pointercancel', 'pointerover', 'pointerout', 'keydown', 'keyup'],
		...['touchstart', 'touchmove', 'touchend', 'touchcancel', 'focusin', 'focusout'],
	];
	for (const type of inputEvents)
		root.addEventListener(type, wake, { capture: true, passive: true });
	for (const type of ['focus', 'blur', 'pointerup'])
		window.addEventListener(type, wake, { passive: true });
	// SDL has just responded to this event by clearing the canvas, even if its size stays the same.
	window.addEventListener('resize', () => call('sandbox_web_redraw'));

	document.addEventListener('visibilitychange', () => call(document.hidden ? 'sandbox_web_save_changes' : 'sandbox_web_wake'));
	window.addEventListener('pagehide', () => call('sandbox_web_save_changes'));

	root.addEventListener('focusout', (event) => {
		if (!root.contains(event.relatedTarget))
			call('sandbox_web_release_keys');
	});

	new IntersectionObserver((entries) => call('sandbox_web_set_visible', entries.at(-1).isIntersecting ? 1 : 0)).observe(root);

	// Browsers only perform clipboard shortcuts on editable elements, so move focus to a hidden text area in the meantime.
	// Wait for the browser to perform the action before returning focus, Firefox does so in a later task than the key press.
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
	// Return focus even without a clipboard event. Forward the key release, otherwise SDL considers it to be held down.
	clipboardProxy.addEventListener('keyup', (event) => {
		returnFocus();
		const { key, code, location, ctrlKey, shiftKey, altKey, metaKey } = event;
		canvas.dispatchEvent(new KeyboardEvent('keyup', { key, code, location, ctrlKey, shiftKey, altKey, metaKey, bubbles: true }));
	});

	const pageScrollKeys = ['End', 'Home', 'PageDown', 'PageUp'];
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
			} else if (pageScrollKeys.includes(event.key)) {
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

	// Handle file drops during the capture phase, they are otherwise consumed by SDL on the canvas.
	const hasFiles = (event) => event.dataTransfer?.types.includes('Files');
	root.addEventListener(
		'dragover',
		(event) => {
			if (previewMode)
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
			if (previewMode)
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

	// SDL only checks the canvas size when the window is resized.
	const simulateWindowResize = () => window.dispatchEvent(new Event('resize'));
	new ResizeObserver(simulateWindowResize).observe(canvas);
	const watchPixelRatio = () => {
		matchMedia(`(resolution: ${devicePixelRatio}dppx)`).addEventListener(
			'change',
			() => {
				simulateWindowResize();
				watchPixelRatio();
			},
			{ once: true },
		);
	};
	watchPixelRatio();

	return module;
}
