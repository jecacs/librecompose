// Research probe for the published alphaTab 1.9.0 core module.
// Run with a local module path and optionally an upstream alphaTab checkout.
// Reads upstream fixtures without copying them. Does not render or play audio.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath, pathToFileURL } from 'node:url'

if (!process.argv[2]) {
  throw new Error('Usage: node notation_probe.mjs /path/to/alphaTab.core.mjs [/path/to/alphaTab]')
}
const alphaTab = await import(pathToFileURL(resolve(process.argv[2])).href)
assert.equal(alphaTab.meta.version, '1.9.0')
assert.equal(alphaTab.meta.commit, '9f1aa10460df1b326123d28a2222f7b20d081e61')
const checkout = process.argv[3]
  ? resolve(process.argv[3])
  : fileURLToPath(new URL('../../../../librecompose-refs/alphaTab/', import.meta.url))
const report = (check, values) => console.log(JSON.stringify({ check, ...values }))
const notesOf = staff => staff.bars.flatMap(bar =>
  bar.voices.flatMap(voice => voice.beats.flatMap(beat => beat.notes)))

const xml = `<?xml version="1.0"?>
<score-partwise version="4.0">
  <part-list><score-part id="P1"><part-name>Bb Clarinet</part-name></score-part></part-list>
  <part id="P1"><measure number="1">
    <attributes>
      <divisions>1</divisions><time><beats>4</beats><beat-type>4</beat-type></time>
      <clef><sign>G</sign><line>2</line></clef>
      <transpose><diatonic>-1</diatonic><chromatic>-2</chromatic></transpose>
    </attributes>
    <note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration><type>quarter</type></note>
    <note><pitch><step>C</step><alter>1</alter><octave>4</octave></pitch><duration>1</duration><type>quarter</type></note>
    <note><pitch><step>D</step><alter>-1</alter><octave>4</octave></pitch><duration>1</duration><type>quarter</type></note>
    <note><rest/><duration>1</duration><type>quarter</type></note>
  </measure></part>
</score-partwise>`
const imported = alphaTab.importer.ScoreLoader.loadScoreFromBytes(new TextEncoder().encode(xml))
const clarinet = imported.tracks[0].staves[0]
const pitches = notesOf(clarinet).map(note => ({
  real: note.realValue,
  display: note.displayValue,
  accidentalMode: note.accidentalMode,
}))
assert.equal(clarinet.transpositionPitch, 0)
assert.equal(clarinet.displayTranspositionPitch, -2)
assert.deepEqual(pitches, [
  { real: 58, display: 60, accidentalMode: alphaTab.model.NoteAccidentalMode.ForceNatural },
  { real: 59, display: 61, accidentalMode: alphaTab.model.NoteAccidentalMode.ForceSharp },
  { real: 59, display: 61, accidentalMode: alphaTab.model.NoteAccidentalMode.ForceFlat },
])
report('MusicXML Bb C4, C#4, Db4', { pitches })

for (const fixture of ['guitarpro5/notes.gp5', 'guitarpro7/notes.gp']) {
  const score = alphaTab.importer.ScoreLoader.loadScoreFromBytes(
    readFileSync(resolve(checkout, 'packages/alphatab/test-data', fixture)))
  assert.equal(score.tracks.length, 1)
  assert.equal(score.masterBars.length, 1)
  assert.equal(score.tracks[0].staves.length, 1)
  const staff = score.tracks[0].staves[0]
  const notes = notesOf(staff)
  assert.equal(staff.showStandardNotation, true)
  assert.equal(staff.showTablature, true)
  assert.equal(notes.length, 28)
  assert.deepEqual(staff.tuning, [64, 59, 55, 50, 45, 40])
  assert.deepEqual([notes[0].string, notes[0].fret, notes[0].realValue, notes[0].displayValue],
    [1, 1, 41, 53])
  report(fixture, {
    tracks: score.tracks.length, sourceStaves: score.tracks[0].staves.length,
    standardAndTab: staff.showStandardNotation && staff.showTablature,
    sourceNotes: notes.length,
    firstNote: { string: notes[0].string, fret: notes[0].fret,
      real: notes[0].realValue, display: notes[0].displayValue },
  })
}

// Tempo expectations follow upstream test/importer/Gp8Importer.test.ts,
// 'beat-tempo-change'. Track/staff/master-bar counts were also checked directly
// in this fixture's Content/score.gpif, independently of the importer output.
const gp8 = alphaTab.importer.ScoreLoader.loadScoreFromBytes(readFileSync(resolve(
  checkout, 'packages/alphatab/test-data/guitarpro8/beat-tempo-change.gp')))
assert.equal(gp8.tracks.length, 1)
assert.equal(gp8.tracks[0].staves.length, 1)
assert.equal(gp8.masterBars.length, 4)
const tempoChanges = gp8.masterBars.slice(0, 2).map(masterBar =>
  masterBar.tempoAutomations.map(automation => [automation.value, automation.ratioPosition]))
assert.deepEqual(tempoChanges, [[[120, 0], [60, 0.5]], [[100, 0], [120, 0.6375]]])
report('guitarpro8/beat-tempo-change.gp', {
  tracks: gp8.tracks.length, sourceStaves: gp8.tracks[0].staves.length,
  masterBars: gp8.masterBars.length, firstTwoBarsTempoBpmAndRatio: tempoChanges,
})

// Expectations follow upstream test/importer/MusicXmlImporter.test.ts,
// 'compressed'. This verifies the actual compressed MXL container path.
const mxl = alphaTab.importer.ScoreLoader.loadScoreFromBytes(readFileSync(resolve(
  checkout, 'packages/alphatab/test-data/musicxml3/compressed.mxl')))
assert.equal(mxl.title, 'Title')
assert.equal(mxl.tracks.length, 1)
assert.equal(mxl.masterBars.length, 1)
report('musicxml3/compressed.mxl', {
  title: mxl.title, tracks: mxl.tracks.length, masterBars: mxl.masterBars.length,
  sourceStaves: mxl.tracks.map(track => track.staves.length),
  sourceNotes: mxl.tracks.flatMap(track => track.staves).flatMap(notesOf).length,
})

const { Score, Track, Staff, MasterBar, Bar, Voice, Beat, Note, Duration } = alphaTab.model
const settings = new alphaTab.Settings()
const score = new Score()
const track = new Track()
const staff = new Staff()
const bar = new Bar()
const voice = new Voice()
staff.showStandardNotation = true
staff.showTablature = false
score.addMasterBar(new MasterBar())
score.addTrack(track)
track.addStaff(staff)
staff.addBar(bar)
bar.addVoice(voice)
score.finish(settings)
assert.equal(voice.beats.length, 0)

const beat = new Beat()
beat.duration = Duration.Quarter
const note = new Note()
note.octave = 5 // alphaTab octave field gives MIDI C4 = 5 * 12.
note.tone = 0
beat.addNote(note)
voice.addBeat(beat)
const rest = new Beat()
rest.duration = Duration.Quarter
voice.addBeat(rest)
score.finish(settings)
assert.equal(note.realValue, 60)
assert.equal(rest.isRest, true)
assert.deepEqual(voice.beats.map(item => [item.playbackStart, item.playbackDuration]),
  [[0, 960], [960, 960]])
note.tone = 2
score.finish(settings)
assert.equal(note.realValue, 62)
report('empty model, insert C4 and rest, change to D4', {
  beats: voice.beats.length, editedPitch: note.realValue,
  timingTicks: voice.beats.map(item => [item.playbackStart, item.playbackDuration]),
})
console.log('PASS — import and model checks only, no rendering, hit-testing, Rust adapter or audio')
