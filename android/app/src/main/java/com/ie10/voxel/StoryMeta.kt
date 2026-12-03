package com.ie10.voxel

import android.content.Context
import org.json.JSONObject

data class ActMeta(
  val index: Int,
  val code: String,
  val title: String,
  val subtitle: String,
  val start: Float,
  val end: Float,
)

data class CharMeta(
  val index: Int,
  val id: String,
  val nameJa: String,
  val nameEn: String,
  val faction: String,
  val factionLabel: String,
  val roleTitle: String,
  val standNameJa: String,
  val standNameEn: String,
  val standAbilityJa: String,
  val accentHex: String,
  val glowHex: String,
)

data class SubtitleMeta(
  val start: Float,
  val end: Float,
  val speaker: String,
  val text: String,
)

data class EyeCatchMeta(
  val start: Float,
  val end: Float,
  val characterId: String,
)

class StoryMeta(
  val duration: Float,
  val acts: List<ActMeta>,
  val characters: List<CharMeta>,
  val subtitles: List<SubtitleMeta>,
  val eyecatches: List<EyeCatchMeta>,
) {
  private val charById: Map<String, CharMeta> = characters.associateBy { it.id }

  fun activeAct(t: Float): ActMeta {
    return acts.firstOrNull { t >= it.start && t < it.end } ?: acts.last()
  }

  fun activeSubtitle(t: Float): SubtitleMeta? {
    return subtitles.firstOrNull { t >= it.start && t <= it.end }
  }

  fun activeEyeCatch(t: Float): CharMeta? {
    val cue = eyecatches.firstOrNull { t >= it.start && t <= it.end } ?: return null
    return charById[cue.characterId]
  }

  companion object {
    fun load(context: Context, assetName: String = "story_meta.json"): StoryMeta {
      val jsonText = context.assets.open(assetName).bufferedReader(Charsets.UTF_8).use { it.readText() }
      val root = JSONObject(jsonText)
      val dur = root.getDouble("duration").toFloat()

      val actsArr = root.getJSONArray("acts")
      val acts = (0 until actsArr.length()).map { i ->
        val o = actsArr.getJSONObject(i)
        ActMeta(
          index = o.getInt("index"),
          code = o.getString("code"),
          title = o.getString("title"),
          subtitle = o.getString("subtitle"),
          start = o.getDouble("start").toFloat(),
          end = o.getDouble("end").toFloat(),
        )
      }

      val charsArr = root.getJSONArray("characters")
      val chars = (0 until charsArr.length()).map { i ->
        val o = charsArr.getJSONObject(i)
        CharMeta(
          index = o.getInt("index"),
          id = o.getString("id"),
          nameJa = o.getString("nameJa"),
          nameEn = o.getString("nameEn"),
          faction = o.getString("faction"),
          factionLabel = o.getString("factionLabel"),
          roleTitle = o.getString("roleTitle"),
          standNameJa = o.getString("standNameJa"),
          standNameEn = o.getString("standNameEn"),
          standAbilityJa = o.getString("standAbilityJa"),
          accentHex = o.getString("accentHex"),
          glowHex = o.getString("glowHex"),
        )
      }

      val subsArr = root.getJSONArray("subtitles")
      val subs = (0 until subsArr.length()).map { i ->
        val o = subsArr.getJSONObject(i)
        SubtitleMeta(
          start = o.getDouble("start").toFloat(),
          end = o.getDouble("end").toFloat(),
          speaker = o.getString("speaker"),
          text = o.getString("text"),
        )
      }

      val ecArr = root.getJSONArray("eyecatches")
      val ecs = (0 until ecArr.length()).map { i ->
        val o = ecArr.getJSONObject(i)
        EyeCatchMeta(
          start = o.getDouble("start").toFloat(),
          end = o.getDouble("end").toFloat(),
          characterId = o.getString("characterId"),
        )
      }

      return StoryMeta(dur, acts, chars, subs, ecs)
    }
  }
}
